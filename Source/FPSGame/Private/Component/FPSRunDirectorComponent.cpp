#include "Component/FPSRunDirectorComponent.h"
#include "AbilitySystem/FPSEconomy.h"
#include "Room/FPSRoomEvent.h"
#include "Data/FPSFloorDefinition.h"                     // UFPSFloorDefinition: pools, weights, rules
#include "Data/FPSRoomDefinition.h"                      // UFPSRoomDefinition, EFPSRoomType
#include "Engine/World.h"                                // GetPlayerControllerIterator, SpawnActor, GetSubsystem, GetTimeSeconds
#include "EngineUtils.h"                                 // TActorIterator
#include "Component/FPSAugmentRewardComponent.h"              // StartRewards, CancelRewards, OnRewardsFinished
#include "Game/FPSGameMode.h"                            // AFPSGameMode::GetAugmentRewards
#include "Game/FPSGameState.h"                           // room, phase, offers and vote replication
#include "GameFramework/GameModeBase.h"                  // AGameModeBase::PlayerCanRestart, RestartPlayer
#include "GameFramework/Pawn.h"                          // APawn
#include "GameFramework/PlayerController.h"              // APlayerController
#include "Room/FPSRoom.h"                                // GetExit, GetExits, GetEntrancePoint, GetChallenge
#include "Room/FPSRoomChallenge.h"                       // StartChallenge, ForceComplete, OnCompleted
#include "Room/FPSRoomDoor.h"                            // SetDoorOpen, SetOffer
#include "Room/FPSRoomExit.h"                            // GetConnectionTransform
#include "Room/FPSRoomHelpers.h"                         // FPSRoom::IsLivingPawn, TeleportPlayerPawn
#include "Room/FPSRoomStreamingSubsystem.h"              // OnRoomShown, FindRoomActor
#include "TimerManager.h"                                // FTimerManager
#include "UObject/Class.h"                               // StaticEnum (phase log)

DEFINE_LOG_CATEGORY_STATIC(LogFPSRun, Log, All);

namespace
{
	constexpr float EntryCheckInterval = 0.25f;
	constexpr float VoteCheckInterval = 0.25f;

	bool IsRestRoom(EFPSRoomType Type)
	{
		return Type == EFPSRoomType::Event || Type == EFPSRoomType::Shop;
	}
}

UFPSRunDirectorComponent::UFPSRunDirectorComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(false);   // the GameMode only exists on the server
}

void UFPSRunDirectorComponent::BeginPlay()
{
	Super::BeginPlay();
	if (!GetOwner() || !GetOwner()->HasAuthority())
		return;

	ActiveSeed = RunSeed != 0 ? RunSeed : FMath::Rand();
	RunRandom.Initialize(ActiveSeed);
	UE_LOG(LogFPSRun, Log, TEXT("Run seed %d (set RunSeed to it to replay this floor)."), ActiveSeed);

	if (UFPSRoomStreamingSubsystem* RoomStreaming = GetWorld()->GetSubsystem<UFPSRoomStreamingSubsystem>())
		RoomShownHandle = RoomStreaming->OnRoomShown.AddUObject(this, &UFPSRunDirectorComponent::OnServerRoomShown);

	if (StartRoom)
	{
		AFPSGameState* FPSGameState = GetWorld()->GetGameState<AFPSGameState>();
		if (!FPSGameState)
		{
			UE_LOG(LogFPSRun, Error, TEXT("StartRoom: the GameState is not an AFPSGameState (check Game State Class on the GameMode BP)."));
			return;
		}
		CurrentRoom.Definition = StartRoom;
		CurrentRoom.Serial = NextSerial++;
		CurrentRoom.LevelTransform = FTransform::Identity;   // the start room sits at the world origin
		CurrentRoom.bElite = false;

		// The players belong to it from the start: they spawn at its Target Points (ChoosePlayerStart).
		FPSGameState->SetCurrentRoom(CurrentRoom);
		FPSGameState->SetPlayersRoomSerial(CurrentRoom.Serial);
		return;   // doors, spawning and the room flow wait for the room to be visible (OnServerRoomShown)
	}

	// Legacy hub: an AFPSRoom placed in the persistent map (it never unloads).
	for (TActorIterator<AFPSRoom> It(GetWorld()); It; ++It)
	{
		HubRoom = *It;
		break;
	}
	if (HubRoom)
		SpawnExitDoors(*HubRoom);
	else
		UE_LOG(LogFPSRun, Warning, TEXT("No StartRoom and no AFPSRoom in the persistent map: nothing to attach the first room to."));
	GenerateOffers();
	SetRoomPhase(EFPSRoomPhase::Exit);   // the hub has nothing to beat
}

void UFPSRunDirectorComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindChallenge();
	if (UWorld* World = GetWorld())
	{
		if (UFPSRoomStreamingSubsystem* RoomStreaming = World->GetSubsystem<UFPSRoomStreamingSubsystem>())
			RoomStreaming->OnRoomShown.Remove(RoomShownHandle);
		World->GetTimerManager().ClearAllTimersForObject(this);
	}
	RoomShownHandle.Reset();
	Super::EndPlay(EndPlayReason);
}

// =====================================================================
//  Transitions
// =====================================================================

void UFPSRunDirectorComponent::OpenExitToRoom(int32 ExitIndex, const UFPSRoomDefinition* Room, bool bElite)
{
	AFPSGameState* FPSGameState = GetWorld()->GetGameState<AFPSGameState>();
	if (!FPSGameState)
	{
		UE_LOG(LogFPSRun, Error, TEXT("OpenExitToRoom: the GameState is not an AFPSGameState (check Game State Class on the GameMode BP)."));
		return;
	}
	if (IsTransitionPending())
		return;
	if (!Room || Room->Level.IsNull())
	{
		UE_LOG(LogFPSRun, Error, TEXT("OpenExitToRoom: %s has no Level set (check the room's data asset)."), *GetNameSafe(Room));
		return;
	}
	if (RoomPhase != EFPSRoomPhase::Exit)
	{
		UE_LOG(LogFPSRun, Warning, TEXT("OpenExitToRoom: the current room isn't done yet."));
		return;
	}

	const AFPSRoom* FromRoom = GetActiveRoom();
	const AFPSRoomExit* Exit = FromRoom ? FromRoom->GetExit(ExitIndex) : nullptr;
	AFPSRoomDoor* Door = ExitDoors.IsValidIndex(ExitIndex) ? ExitDoors[ExitIndex].Get() : nullptr;
	if (!Exit || !Door)
	{
		UE_LOG(LogFPSRun, Error, TEXT("OpenExitToRoom: exit %d doesn't exist on %s (check its Exits list)."), ExitIndex, *GetNameSafe(FromRoom));
		return;
	}

	PendingRoom = FFPSRoomInstance();
	PendingRoom.Definition = Room;
	PendingRoom.Serial = NextSerial++;
	PendingRoom.LevelTransform = Exit->GetConnectionTransform();   // the new room's entrance lands on this exit
	PendingRoom.bElite = bElite && Room->IsChallenge() && Room->bCanBeElite;

	Step = ETransitionStep::Loading;
	TransitionDoor = Door;
	bServerRoomShown = false;
	ReadyPlayers.Reset();
	SetRoomPhase(EFPSRoomPhase::None);   // between rooms (stops the vote)
	GetWorld()->GetTimerManager().SetTimer(LoadTimeoutTimer, this, &UFPSRunDirectorComponent::OpenTransitionDoor, LoadTimeout, false);

	FPSGameState->SetCurrentRoom(PendingRoom);   // streams it on the server now, on each client when it replicates
}

void UFPSRunDirectorComponent::OpenNextTestRoom()
{
	if (TestRoomSequence.IsEmpty() || IsTransitionPending() || RoomPhase != EFPSRoomPhase::Exit)
		return;
	const FFPSTestRoom& Entry = TestRoomSequence[TestRoomIndex % TestRoomSequence.Num()];
	if (!Entry.Room)
		UE_LOG(LogFPSRun, Error, TEXT("TestRoomSequence[%d] has no Room set."), TestRoomIndex % TestRoomSequence.Num());
	++TestRoomIndex;
	OpenExitToRoom(0, Entry.Room, Entry.bElite);
}

void UFPSRunDirectorComponent::NotifyPlayerRoomShown(const APlayerController* Player, int32 Serial)
{
	if (!Player)
		return;
	ShownRoomsByPlayer.FindOrAdd(TWeakObjectPtr<const APlayerController>(Player)).Add(Serial);
	SpawnWaitingPlayers();   // a player still without a pawn may now have the room to stand in

	if (Step != ETransitionStep::Loading || Serial != PendingRoom.Serial)
		return;   // not the room of a transition in progress
	ReadyPlayers.Add(Player);
	TryOpenTransitionDoor();
}

void UFPSRunDirectorComponent::OnServerRoomShown(int32 Serial)
{
	if (StartRoom && !bStartRoomReady && Serial == CurrentRoom.Serial)
	{
		// The start room is ready on the server: give it doors, spawn whoever already has it, start its flow.
		bStartRoomReady = true;
		if (const AFPSRoom* Room = FindRoomActor(Serial))
			SpawnExitDoors(*Room);
		else
			UE_LOG(LogFPSRun, Error, TEXT("Start room: no AFPSRoom in its level."));
		SpawnWaitingPlayers();
		BeginCurrentRoom();
		return;
	}

	if (Step != ETransitionStep::Loading || Serial != PendingRoom.Serial)
		return;
	bServerRoomShown = true;   // the server needs the room too: its collision moves the pawns
	TryOpenTransitionDoor();
}

void UFPSRunDirectorComponent::TryOpenTransitionDoor()
{
	if (Step != ETransitionStep::Loading || !bServerRoomShown)
		return;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PlayerController = It->Get();
		if (PlayerController && !ReadyPlayers.Contains(PlayerController))
			return;   // someone is still loading: opening now would show them a hole
	}
	OpenTransitionDoor();
}

void UFPSRunDirectorComponent::OpenTransitionDoor()
{
	GetWorld()->GetTimerManager().ClearTimer(LoadTimeoutTimer);
	if (Step != ETransitionStep::Loading)
		return;

	const AFPSRoom* NewRoom = FindRoomActor(PendingRoom.Serial);
	if (!NewRoom || !TransitionDoor)
	{
		UE_LOG(LogFPSRun, Error, TEXT("Room %d: no AFPSRoom in its level, or it never loaded on the server. The door stays shut."), PendingRoom.Serial);
		Step = ETransitionStep::None;
		PendingRoom = FFPSRoomInstance();
		TransitionDoor = nullptr;
		SetRoomPhase(EFPSRoomPhase::Exit);   // still in the old room, which is done: let them vote again
		return;
	}
	if (FVector::Dist(NewRoom->GetActorLocation(), TransitionDoor->GetActorLocation()) > 1.f)
	{
		UE_LOG(LogFPSRun, Warning, TEXT("%s: its AFPSRoom isn't at the level origin, the room won't line up with the door."),
			*GetNameSafe(NewRoom));
	}

	Step = ETransitionStep::WaitingForEntry;
	TransitionDoor->SetDoorOpen(true);

	FTimerManager& TimerManager = GetWorld()->GetTimerManager();
	TimerManager.SetTimer(EntryCheckTimer, this, &UFPSRunDirectorComponent::CheckPlayersEntered, EntryCheckInterval, true);
	if (StragglerTimeout > 0.f)
		TimerManager.SetTimer(StragglerTimer, this, &UFPSRunDirectorComponent::MoveStragglers, StragglerTimeout, false);
}

bool UFPSRunDirectorComponent::HasEntered(const APawn& Pawn) const
{
	if (!TransitionDoor)
		return false;
	// The door's +X points into the new room: distance along it from the doorway plane.
	const FVector FromDoor = Pawn.GetActorLocation() - TransitionDoor->GetActorLocation();
	return FVector::DotProduct(FromDoor, TransitionDoor->GetActorForwardVector()) >= EnterDepth;
}

void UFPSRunDirectorComponent::CheckPlayersEntered()
{
	if (Step != ETransitionStep::WaitingForEntry)
		return;

	bool bAnyLiving = false;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PlayerController = It->Get();
		const APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
		if (!FPSRoom::IsLivingPawn(Pawn))
			continue;   // dead players don't hold the door: they respawn inside the new room
		bAnyLiving = true;
		if (!HasEntered(*Pawn))
			return;
	}
	if (bAnyLiving)
		CompleteEntry();   // nobody alive = wait (a respawn comes back on this side)
}

void UFPSRunDirectorComponent::MoveStragglers()
{
	if (Step != ETransitionStep::WaitingForEntry)
		return;
	AFPSRoom* NewRoom = FindRoomActor(PendingRoom.Serial);
	if (!NewRoom)
		return;

	int32 PlayerIndex = 0;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PlayerController = It->Get();
		APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
		if (!FPSRoom::IsLivingPawn(Pawn) || HasEntered(*Pawn))
			continue;
		const AActor* Entrance = NewRoom->GetEntrancePoint(PlayerIndex++);
		FPSRoom::TeleportPlayerPawn(*Pawn, Entrance->GetActorLocation(), Entrance->GetActorRotation().Yaw);
	}
	CheckPlayersEntered();
}

void UFPSRunDirectorComponent::CompleteEntry()
{
	FTimerManager& TimerManager = GetWorld()->GetTimerManager();
	TimerManager.ClearTimer(EntryCheckTimer);
	TimerManager.ClearTimer(StragglerTimer);

	Step = ETransitionStep::Closing;
	TransitionDoor->SetDoorOpen(false);   // nobody is in the doorway: every living player is EnterDepth past it
	TransitionDoor->SetOffer(FFPSRoomOffer());   // now an entrance: it leads nowhere

	// The exits not taken lead nowhere now.
	for (const TObjectPtr<AFPSRoomDoor>& Door : ExitDoors)
	{
		if (Door && Door != TransitionDoor)
			Door->Destroy();
	}
	ExitDoors.Reset();
	CurrentOffers.Reset();
	PublishOffers();
	// Whatever room was left, its shelves close (no buying from the next room).
	if (UFPSAugmentRewardComponent* Rewards = GetRewardComponent())
		Rewards->CloseShops();
	
	// The room being left: its events stop (no gambling from the next room). GetActiveRoom is still the old one here.
	if (const AFPSRoom* LeftRoom = GetActiveRoom())
	{
		for (const TObjectPtr<AFPSRoomEvent>& Event : LeftRoom->GetEvents())
		{
			if (Event)
				Event->EndEvent();
		}
	}
	// The door we used becomes the new room's (closed) entrance; the old entrance goes with the old room.
	DoorToRemoveWithOldRoom = EntranceDoor;
	EntranceDoor = TransitionDoor;
	TransitionDoor = nullptr;

	// From now on respawns happen in the new room.
	CurrentRoom = PendingRoom;
	PendingRoom = FFPSRoomInstance();

	// Floor bookkeeping (the generator's rules read these).
	++FloorRoomIndex;
	if (const UFPSRoomDefinition* Entered = CurrentRoom.Definition)
	{
		VisitedRooms.AddUnique(Entered);
		if (Entered->RoomType == EFPSRoomType::Shop)
			++ShopsVisited;
	}

	TimerManager.SetTimer(CloseTimer, this, &UFPSRunDirectorComponent::FinishTransition, FMath::Max(DoorCloseTime, 0.01f), false);
}

void UFPSRunDirectorComponent::FinishTransition()
{
	Step = ETransitionStep::None;

	if (DoorToRemoveWithOldRoom)
	{
		DoorToRemoveWithOldRoom->Destroy();
		DoorToRemoveWithOldRoom = nullptr;
	}
	if (AFPSGameState* FPSGameState = GetWorld()->GetGameState<AFPSGameState>())
		FPSGameState->SetPlayersRoomSerial(CurrentRoom.Serial);   // every room older than this one unloads everywhere

	if (const AFPSRoom* NewRoom = FindRoomActor(CurrentRoom.Serial))
		SpawnExitDoors(*NewRoom);

	BeginCurrentRoom();   // door shut behind them: the room starts
}

// =====================================================================
//  Room flow
// =====================================================================

void UFPSRunDirectorComponent::BeginCurrentRoom()
{
	UnbindChallenge();   // the previous room's challenge is gone (or about to be)
	GenerateOffers();    // the doors show what's behind them right away (the vote waits for Exit)

	AFPSRoom* Room = GetActiveRoom();
	const UFPSRoomDefinition* Definition = CurrentRoom.Definition;

	// Shop room: every player's shelf is rolled now (the vote is open at the same time: shop, then leave).
	if (Definition && Definition->RoomType == EFPSRoomType::Shop)
	{
		if (UFPSAugmentRewardComponent* Rewards = GetRewardComponent())
			Rewards->OpenShops();
	}

	// The room's interactables wake up (any room type may have some).
	if (Room)
	{
		for (const TObjectPtr<AFPSRoomEvent>& Event : Room->GetEvents())
		{
			if (Event)
				Event->StartEvent();
		}
	}
	if (Definition && Definition->RoomType == EFPSRoomType::Event && (!Room || Room->GetEvents().IsEmpty()))
		UE_LOG(LogFPSRun, Warning, TEXT("%s is an Event room but its AFPSRoom lists no Events."), *GetNameSafe(Definition));

	if (!Room || !Definition || !Definition->IsChallenge())
	{
		SetRoomPhase(EFPSRoomPhase::Exit);   // start, event, shop: free to use, free to leave
		return;
	}

	AFPSRoomChallenge* Challenge = Room->GetChallenge();
	if (!Challenge)
	{
		UE_LOG(LogFPSRun, Error, TEXT("%s is a challenge room but its AFPSRoom has no Challenge set: skipping to the reward."),
			*GetNameSafe(Definition));
		BeginReward();
		return;
	}

	ActiveChallenge = Challenge;
	ChallengeCompletedHandle = Challenge->OnCompleted.AddUObject(this, &UFPSRunDirectorComponent::OnChallengeCompleted);
	SetRoomPhase(EFPSRoomPhase::Challenge);
	Challenge->StartChallenge(*Room, CurrentRoom.bElite);
}


void UFPSRunDirectorComponent::OnChallengeCompleted()
{
	UnbindChallenge();
	BeginReward();
}

void UFPSRunDirectorComponent::BeginReward()
{
	SetRoomPhase(EFPSRoomPhase::Reward);
	FPSEconomy::GrantETFToTeam(GetWorld(), CurrentRoom.bElite ? RoomClearETF * EliteRewardMultiplier : RoomClearETF,
	/*bLivingOnly=*/false);   // the whole team cleared the room
	UFPSAugmentRewardComponent* Rewards = GetRewardComponent();
	if (Rewards && Rewards->StartRewards(CurrentRoom.bElite))
	{
		RewardsFinishedHandle = Rewards->OnRewardsFinished.AddUObject(this, &UFPSRunDirectorComponent::OnRewardsFinished);
		return;   // Exit once every player has picked
	}
	SetRoomPhase(EFPSRoomPhase::Exit);   // nothing to pick (no pools, everything maxed)
}

void UFPSRunDirectorComponent::OnRewardsFinished()
{
	if (UFPSAugmentRewardComponent* Rewards = GetRewardComponent())
		Rewards->OnRewardsFinished.Remove(RewardsFinishedHandle);
	RewardsFinishedHandle.Reset();
	SetRoomPhase(EFPSRoomPhase::Exit);
}

void UFPSRunDirectorComponent::SkipRewards()
{
	if (RoomPhase != EFPSRoomPhase::Reward)
		return;
	if (UFPSAugmentRewardComponent* Rewards = GetRewardComponent())
	{
		Rewards->OnRewardsFinished.Remove(RewardsFinishedHandle);
		Rewards->CancelRewards();
	}
	RewardsFinishedHandle.Reset();
	SetRoomPhase(EFPSRoomPhase::Exit);
}

void UFPSRunDirectorComponent::CompleteCurrentRoom()
{
	if (AFPSRoomChallenge* Challenge = ActiveChallenge.Get())
		Challenge->ForceComplete();
	else
		UE_LOG(LogFPSRun, Log, TEXT("CompleteCurrentRoom: no challenge running."));
}

void UFPSRunDirectorComponent::SetRoomPhase(EFPSRoomPhase NewPhase)
{
	if (RoomPhase == NewPhase)
		return;
	const bool bLeavingExit = RoomPhase == EFPSRoomPhase::Exit;
	RoomPhase = NewPhase;
	UE_LOG(LogFPSRun, Log, TEXT("Room %d (%s%s): phase %s"), CurrentRoom.Serial, *GetNameSafe(CurrentRoom.Definition.Get()),
		CurrentRoom.bElite ? TEXT(", elite") : TEXT(""),
		*StaticEnum<EFPSRoomPhase>()->GetNameStringByValue(static_cast<int64>(NewPhase)));

	if (AFPSGameState* FPSGameState = GetWorld()->GetGameState<AFPSGameState>())
		FPSGameState->SetRoomPhase(NewPhase);

	if (bLeavingExit)
		StopVoting();

	if (NewPhase != EFPSRoomPhase::Exit)
		return;
	if (Floor)
	{
		// Exit in the boss room = the boss is beaten (and the augments picked): the floor is done.
		const UFPSRoomDefinition* Here = CurrentRoom.Definition;
		if (Here && Here->RoomType == EFPSRoomType::Boss && !bFloorComplete)
		{
			bFloorComplete = true;
			UE_LOG(LogFPSRun, Log, TEXT("Floor %s complete."), *GetNameSafe(Floor));
		}
		StartVoting();
	}
	else if (bAutoAdvance && !TestRoomSequence.IsEmpty())
	{
		GetWorld()->GetTimerManager().SetTimer(AutoAdvanceTimer, this, &UFPSRunDirectorComponent::OpenNextTestRoom,
			FMath::Max(AutoAdvanceDelay, 0.01f), false);   // 0 would mean "clear the timer"
	}
}

void UFPSRunDirectorComponent::UnbindChallenge()
{
	if (AFPSRoomChallenge* Challenge = ActiveChallenge.Get())
		Challenge->OnCompleted.Remove(ChallengeCompletedHandle);
	ActiveChallenge.Reset();
	ChallengeCompletedHandle.Reset();
}

UFPSAugmentRewardComponent* UFPSRunDirectorComponent::GetRewardComponent() const
{
	const AFPSGameMode* GameMode = Cast<AFPSGameMode>(GetOwner());
	return GameMode ? GameMode->GetAugmentRewards() : nullptr;
}

// =====================================================================
//  Floor generation
// =====================================================================

void UFPSRunDirectorComponent::GenerateOffers()
{
	CurrentOffers.Reset();

	if (Floor)
	{
		const UFPSRoomDefinition* Here = CurrentRoom.Definition;
		if (Here && Here->RoomType == EFPSRoomType::Boss)
		{
			bFloorComplete = true;   // R7 chains the next floor; for now the doors lead nowhere
			UE_LOG(LogFPSRun, Log, TEXT("Floor %s complete."), *GetNameSafe(Floor));
		}
		else if (FloorRoomIndex >= Floor->RoomCount)
		{
			// Every regular room played: every door leads to the boss.
			const UFPSRoomDefinition* Boss = PickRoom(EFPSRoomType::Boss, CurrentOffers);
			for (int32 ExitIndex = 0; ExitIndex < ExitDoors.Num(); ++ExitIndex)
			{
				FFPSRoomOffer BossOffer;
				BossOffer.Room = Boss;
				CurrentOffers.Add(BossOffer);
			}
		}
		else
		{
			for (int32 ExitIndex = 0; ExitIndex < ExitDoors.Num(); ++ExitIndex)
			{
				FFPSRoomOffer Offer;
				RollOffer(CurrentOffers, Offer);   // may stay invalid: that door leads nowhere this time
				CurrentOffers.Add(Offer);
			}
		}
	}
	PublishOffers();
}

bool UFPSRunDirectorComponent::RollOffer(const TArray<FFPSRoomOffer>& Batch, FFPSRoomOffer& OutOffer)
{
	OutOffer = FFPSRoomOffer();
	const int32 NextRoomIndex = FloorRoomIndex + 1;
	const UFPSRoomDefinition* Here = CurrentRoom.Definition;
	const bool bHereIsRest = Here && IsRestRoom(Here->RoomType);
	const auto BatchHasType = [&Batch](EFPSRoomType Type)
	{
		return Batch.ContainsByPredicate([Type](const FFPSRoomOffer& Offer) { return Offer.Room && Offer.Room->RoomType == Type; });
	};

	// 1. A type, under the floor rules.
	struct FTypeChoice
	{
		EFPSRoomType Type;
		float Weight;
	};
	FTypeChoice Types[] =
	{
		{ EFPSRoomType::Combat,      Floor->TypeWeights.Combat },
		{ EFPSRoomType::Platforming, Floor->TypeWeights.Platforming },
		{ EFPSRoomType::Event,       Floor->TypeWeights.Event },
		{ EFPSRoomType::Shop,        Floor->TypeWeights.Shop },
	};
	float TotalWeight = 0.f;
	for (FTypeChoice& Choice : Types)
	{
		if (IsRestRoom(Choice.Type) && Floor->bNoBackToBackRestRooms && bHereIsRest)
			Choice.Weight = 0.f;   // no two breathers in a row
		if (Choice.Type == EFPSRoomType::Shop
			&& (ShopsVisited >= Floor->MaxShops || NextRoomIndex < Floor->MinRoomIndexForShop || BatchHasType(EFPSRoomType::Shop)))
			Choice.Weight = 0.f;   // shop budget, too early, or already behind another door
		if (Choice.Weight > 0.f && BatchHasType(Choice.Type))
			Choice.Weight *= Floor->RepeatTypeWeightScale;   // variety between the doors
		if (Choice.Weight > 0.f && !HasRoomOfType(Choice.Type, Batch))
			Choice.Weight = 0.f;   // nothing of that type left to offer
		TotalWeight += Choice.Weight;
	}
	if (TotalWeight <= 0.f)
		return false;

	EFPSRoomType RolledType = Types[0].Type;
	float TypeRoll = RunRandom.FRandRange(0.f, TotalWeight);
	for (const FTypeChoice& Choice : Types)
	{
		if (Choice.Weight <= 0.f)
			continue;
		RolledType = Choice.Type;
		TypeRoll -= Choice.Weight;
		if (TypeRoll <= 0.f)
			break;
	}

	// 2. A room of that type.
	OutOffer.Room = PickRoom(RolledType, Batch);
	if (!OutOffer.Room)
		return false;

	// 3. Elite?
	OutOffer.bElite = OutOffer.Room->IsChallenge() && OutOffer.Room->bCanBeElite
		&& NextRoomIndex >= Floor->MinRoomIndexForElite && RunRandom.FRand() < Floor->EliteChance;
	return true;
}

const UFPSRoomDefinition* UFPSRunDirectorComponent::PickRoom(EFPSRoomType Type, const TArray<FFPSRoomOffer>& Batch)
{
	if (!Floor)
		return nullptr;
	const TArray<TObjectPtr<const UFPSRoomDefinition>>& Pool = (Type == EFPSRoomType::Boss) ? Floor->BossRooms : Floor->Rooms;
	const auto IsOnAnotherDoor = [&Batch](const UFPSRoomDefinition* Room)
	{
		return Batch.ContainsByPredicate([Room](const FFPSRoomOffer& Offer) { return Offer.Room == Room; });
	};

	// Pass 0: rooms not played yet on this floor. Pass 1: any (small pools run dry).
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		TArray<const UFPSRoomDefinition*, TInlineAllocator<16>> Candidates;
		float TotalWeight = 0.f;
		for (const TObjectPtr<const UFPSRoomDefinition>& Room : Pool)
		{
			if (!Room || Room->RoomType != Type || Room->Weight <= 0.f || Room->Level.IsNull() || IsOnAnotherDoor(Room))
				continue;
			if (Pass == 0 && VisitedRooms.Contains(Room))
				continue;
			Candidates.Add(Room);
			TotalWeight += Room->Weight;
		}
		if (Candidates.IsEmpty())
			continue;

		float RoomRoll = RunRandom.FRandRange(0.f, TotalWeight);
		for (const UFPSRoomDefinition* Candidate : Candidates)
		{
			RoomRoll -= Candidate->Weight;
			if (RoomRoll <= 0.f)
				return Candidate;
		}
		return Candidates.Last();   // float rounding
	}
	return nullptr;
}

bool UFPSRunDirectorComponent::HasRoomOfType(EFPSRoomType Type, const TArray<FFPSRoomOffer>& Batch) const
{
	if (!Floor)
		return false;
	for (const TObjectPtr<const UFPSRoomDefinition>& Room : Floor->Rooms)
	{
		if (Room && Room->RoomType == Type && Room->Weight > 0.f && !Room->Level.IsNull()
			&& !Batch.ContainsByPredicate([&Room](const FFPSRoomOffer& Offer) { return Offer.Room == Room; }))
			return true;
	}
	return false;
}

void UFPSRunDirectorComponent::PublishOffers()
{
	for (int32 ExitIndex = 0; ExitIndex < ExitDoors.Num(); ++ExitIndex)
	{
		if (AFPSRoomDoor* Door = ExitDoors[ExitIndex])
			Door->SetOffer(CurrentOffers.IsValidIndex(ExitIndex) ? CurrentOffers[ExitIndex] : FFPSRoomOffer());
	}
	if (AFPSGameState* FPSGameState = GetWorld()->GetGameState<AFPSGameState>())
		FPSGameState->SetRoomOffers(CurrentOffers);
}

void UFPSRunDirectorComponent::RerollOffers()
{
	if (IsTransitionPending())
		return;
	GenerateOffers();
	VoteDeadline = -1.f;   // the doors changed: a running vote starts over
	ConsensusTime = -1.f;
}

// =====================================================================
//  Vote
// =====================================================================

void UFPSRunDirectorComponent::StartVoting()
{
	VoteDeadline = -1.f;
	ConsensusTime = -1.f;
	if (!CurrentOffers.ContainsByPredicate([](const FFPSRoomOffer& Offer) { return Offer.IsValid(); }))
	{
		if (!bFloorComplete)
			UE_LOG(LogFPSRun, Warning, TEXT("Exit phase but no door leads anywhere (empty pools?)."));
		return;
	}
	GetWorld()->GetTimerManager().SetTimer(VoteCheckTimer, this, &UFPSRunDirectorComponent::CheckVotes, VoteCheckInterval, true);
}

void UFPSRunDirectorComponent::StopVoting()
{
	GetWorld()->GetTimerManager().ClearTimer(VoteCheckTimer);
	VoteDeadline = -1.f;
	ConsensusTime = -1.f;
	if (AFPSGameState* FPSGameState = GetWorld()->GetGameState<AFPSGameState>())
		FPSGameState->SetVoteState(TArray<int32>(), -1.f, -1.f);
}

int32 UFPSRunDirectorComponent::FindVotedExit(const APawn& Pawn) const
{
	int32 BestExit = INDEX_NONE;
	float BestDistanceSquared = FMath::Square(VoteRadius);
	for (int32 ExitIndex = 0; ExitIndex < ExitDoors.Num(); ++ExitIndex)
	{
		const AFPSRoomDoor* Door = ExitDoors[ExitIndex];
		if (!Door || !CurrentOffers.IsValidIndex(ExitIndex) || !CurrentOffers[ExitIndex].IsValid())
			continue;
		const FVector FromDoor = Pawn.GetActorLocation() - Door->GetActorLocation();
		if (FVector::DotProduct(FromDoor, Door->GetActorForwardVector()) > 0.f)
			continue;   // the door's +X points out of the room: only its room side counts
		const float DistanceSquared = FromDoor.SizeSquared2D();
		if (DistanceSquared <= BestDistanceSquared)
		{
			BestDistanceSquared = DistanceSquared;
			BestExit = ExitIndex;
		}
	}
	return BestExit;
}

void UFPSRunDirectorComponent::CheckVotes()
{
	if (RoomPhase != EFPSRoomPhase::Exit || IsTransitionPending())
		return;

	TArray<int32> Votes;
	Votes.Init(0, CurrentOffers.Num());
	int32 LivingCount = 0;
	int32 VoterCount = 0;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PlayerController = It->Get();
		const APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
		if (!FPSRoom::IsLivingPawn(Pawn))
			continue;   // the dead don't vote (and aren't waited for)
		++LivingCount;
		const int32 VotedExit = FindVotedExit(*Pawn);
		if (Votes.IsValidIndex(VotedExit))
		{
			++Votes[VotedExit];
			++VoterCount;
		}
	}

	const float Now = GetWorld()->GetTimeSeconds();
	if (VoterCount == 0)
	{
		VoteDeadline = -1.f;   // everyone walked away: the timer starts over with the next vote
		ConsensusTime = -1.f;
	}
	else
	{
		if (VoteDeadline < 0.f)
			VoteDeadline = Now + VoteDuration;
		const bool bUnanimous = VoterCount == LivingCount && Votes.Contains(VoterCount);
		if (!bUnanimous)
			ConsensusTime = -1.f;
		else if (ConsensusTime < 0.f)
			ConsensusTime = Now + ConsensusDelay;
	}

	if (AFPSGameState* FPSGameState = GetWorld()->GetGameState<AFPSGameState>())
		FPSGameState->SetVoteState(Votes, VoteDeadline, ConsensusTime);

	if ((ConsensusTime >= 0.f && Now >= ConsensusTime) || (VoteDeadline >= 0.f && Now >= VoteDeadline))
		ResolveVote(Votes);
}

void UFPSRunDirectorComponent::ResolveVote(const TArray<int32>& Votes)
{
	int32 BestCount = 0;
	TArray<int32, TInlineAllocator<4>> Tied;
	for (int32 ExitIndex = 0; ExitIndex < Votes.Num(); ++ExitIndex)
	{
		if (Votes[ExitIndex] > BestCount)
		{
			BestCount = Votes[ExitIndex];
			Tied.Reset();
		}
		if (Votes[ExitIndex] == BestCount && BestCount > 0)
			Tied.Add(ExitIndex);
	}
	if (Tied.IsEmpty())
		return;

	const int32 ChosenExit = Tied[RunRandom.RandHelper(Tied.Num())];
	ForceChooseExit(ChosenExit);
}

void UFPSRunDirectorComponent::ForceChooseExit(int32 ExitIndex)
{
	if (RoomPhase != EFPSRoomPhase::Exit || !CurrentOffers.IsValidIndex(ExitIndex) || !CurrentOffers[ExitIndex].IsValid())
		return;
	const FFPSRoomOffer Offer = CurrentOffers[ExitIndex];   // copy: OpenExitToRoom changes the phase, which clears the vote
	UE_LOG(LogFPSRun, Log, TEXT("Door %d chosen: %s%s"), ExitIndex, *GetNameSafe(Offer.Room.Get()), Offer.bElite ? TEXT(" (elite)") : TEXT(""));
	OpenExitToRoom(ExitIndex, Offer.Room, Offer.bElite);
}

// =====================================================================
//  Helpers
// =====================================================================

const TCHAR* UFPSRunDirectorComponent::GetTransitionStepName() const
{
	switch (Step)
	{
	case ETransitionStep::Loading:         return TEXT("Loading (waiting for every machine)");
	case ETransitionStep::WaitingForEntry: return TEXT("Door open (waiting for every living player)");
	case ETransitionStep::Closing:         return TEXT("Closing (old room unloads next)");
	default:                               return TEXT("None");
	}
}

bool UFPSRunDirectorComponent::CanPlayerSpawn(const APlayerController* Player) const
{
	if (!StartRoom)
		return true;   // legacy hub: Player Starts in the persistent map, always loaded
	if (!bStartRoomReady || CurrentRoom.Serial == INDEX_NONE)
		return false;  // the server doesn't have the room yet
	const TSet<int32>* Shown = ShownRoomsByPlayer.Find(TWeakObjectPtr<const APlayerController>(Player));
	return Shown && Shown->Contains(CurrentRoom.Serial);   // their machine has the floor they will stand on
}

void UFPSRunDirectorComponent::SpawnWaitingPlayers()
{
	AGameModeBase* GameMode = Cast<AGameModeBase>(GetOwner());
	if (!GameMode)
		return;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PlayerController = It->Get();
		if (PlayerController && !PlayerController->GetPawn() && GameMode->PlayerCanRestart(PlayerController))
			GameMode->RestartPlayer(PlayerController);   // → ChoosePlayerStart: the current room's Target Points
	}
}

void UFPSRunDirectorComponent::SpawnExitDoors(const AFPSRoom& Room)
{
	ExitDoors.Reset();
	const TSubclassOf<AFPSRoomDoor> ClassToSpawn = DoorClass ? DoorClass : TSubclassOf<AFPSRoomDoor>(AFPSRoomDoor::StaticClass());

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;   // the doorway is its place

	for (const TObjectPtr<AFPSRoomExit>& Exit : Room.GetExits())
	{
		// Spawned in the persistent level (SpawnActor's default): it must outlive the room it was spawned for.
		AFPSRoomDoor* Door = Exit
			? GetWorld()->SpawnActor<AFPSRoomDoor>(ClassToSpawn, Exit->GetConnectionTransform(), SpawnParams)
			: nullptr;
		ExitDoors.Add(Door);   // keep the slot even when empty: index = exit index
	}
}

AFPSRoom* UFPSRunDirectorComponent::GetCurrentRoomActor() const
{
	return CurrentRoom.Serial != INDEX_NONE ? FindRoomActor(CurrentRoom.Serial) : nullptr;
}

AFPSRoom* UFPSRunDirectorComponent::GetActiveRoom() const
{
	return CurrentRoom.Serial != INDEX_NONE ? FindRoomActor(CurrentRoom.Serial) : HubRoom.Get();
}

AFPSRoom* UFPSRunDirectorComponent::FindRoomActor(int32 Serial) const
{
	const UWorld* World = GetWorld();
	const UFPSRoomStreamingSubsystem* RoomStreaming = World ? World->GetSubsystem<UFPSRoomStreamingSubsystem>() : nullptr;
	return RoomStreaming ? RoomStreaming->FindRoomActor(Serial) : nullptr;
}
