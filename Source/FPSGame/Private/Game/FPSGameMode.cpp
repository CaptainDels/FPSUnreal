#include "Game/FPSGameMode.h"
#include "GameFramework/Pawn.h"
#include "Character/FPSPlayerCharacter.h"   
#include "Component/FPSAugmentRewardComponent.h"
#include "Data/FPSClassDefinition.h"        
#include "GameFramework/Controller.h"       
#include "Component/FPSLoadoutComponent.h"     
#include "Player/FPSPlayerState.h"          
#include "Component/FPSSpawnDirectorComponent.h"
#include "Game/FPSGameState.h"                    // AFPSGameState::StaticClass
#include "Room/FPSRoom.h"                         // AFPSRoom::GetEntrancePoint
#include "Component/FPSRunDirectorComponent.h"         // UFPSRunDirectorComponent::GetCurrentRoomActor

AFPSGameMode::AFPSGameMode()
{
	PlayerStateClass = AFPSPlayerState::StaticClass();
	GameStateClass = AFPSGameState::StaticClass();
	SpawnDirector = CreateDefaultSubobject<UFPSSpawnDirectorComponent>(TEXT("SpawnDirector"));
	RunDirector = CreateDefaultSubobject<UFPSRunDirectorComponent>(TEXT("RunDirector"));
	AugmentRewards = CreateDefaultSubobject<UFPSAugmentRewardComponent>(TEXT("AugmentRewards"));
}

UFPSLoadoutComponent* AFPSGameMode::GetLoadoutComponent(const AController* Controller) const
{
	const AFPSPlayerState* FPSPlayerState = Controller ? Controller->GetPlayerState<AFPSPlayerState>() : nullptr;
	return FPSPlayerState ? FPSPlayerState->GetLoadoutComponent() : nullptr;
}

void AFPSGameMode::GenericPlayerInitialization(AController* NewPlayer)
{
	Super::GenericPlayerInitialization(NewPlayer);
	const AFPSPlayerState* FPSPlayerState = NewPlayer ? NewPlayer->GetPlayerState<AFPSPlayerState>() : nullptr;
	UFPSLoadoutComponent* Loadout = FPSPlayerState ? FPSPlayerState->GetLoadoutComponent() : nullptr;
	if (!Loadout || Loadout->GetClassDefinition())
		return;
	// The lobby pick (copied over by seamless travel) wins; DefaultClassDefinition covers playing LVL_Test directly.
	const UFPSClassDefinition* ChosenClass = FPSPlayerState->GetSelectedClass();
	if (!ChosenClass)
		ChosenClass = DefaultClassDefinition;
	if (ChosenClass)
		Loadout->SetClassDefinition(ChosenClass);
}

UClass* AFPSGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	if (const UFPSLoadoutComponent* Loadout = GetLoadoutComponent(InController))
	{
		const UFPSClassDefinition* ClassDefinition = Loadout->GetClassDefinition();
		if (ClassDefinition && ClassDefinition->PawnClass)
			return ClassDefinition->PawnClass;
	}
	return Super::GetDefaultPawnClassForController_Implementation(InController);
}

AActor* AFPSGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	if (AFPSRoom* Room = RunDirector ? RunDirector->GetCurrentRoomActor() : nullptr)
		return Room->GetEntrancePoint(0);
	return Super::ChoosePlayerStart_Implementation(Player);   // hub / maps without rooms: Player Starts as before
}

bool AFPSGameMode::ShouldSpawnAtStartSpot(AController* Player)
{
	if (RunDirector && RunDirector->GetCurrentRoomActor())
		return false;   // the remembered StartSpot is in the hub (or an unloaded room)
	return Super::ShouldSpawnAtStartSpot(Player);
}

bool AFPSGameMode::PlayerCanRestart_Implementation(APlayerController* Player)
{
	if (RunDirector && !RunDirector->CanPlayerSpawn(Player))
		return false;   // the run director spawns them itself once their machine has the room
	return Super::PlayerCanRestart_Implementation(Player);
}


void AFPSGameMode::RespawnPlayer(AController* Controller)
{
	if (!Controller)
		return;
	if (APawn* OldPawn = Controller->GetPawn())
	{
		Controller->UnPossess();   // → AFPSPlayerCharacter::UnPossessed: unbind health, clear avatar
		OldPawn->Destroy();
	}
	if (UFPSLoadoutComponent* Loadout = GetLoadoutComponent(Controller))
		Loadout->ResetForRespawn();   // full health, no leftover statuses/cooldowns, no Status.Dead
	RestartPlayer(Controller);   // engine: FindPlayerStart → ChoosePlayerStart (room entrance in a run)
}
