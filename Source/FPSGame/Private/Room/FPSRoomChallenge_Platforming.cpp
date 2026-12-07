#include "Room/FPSRoomChallenge_Platforming.h"
#include "AbilitySystemComponent.h"               // ApplyGameplayEffectToSelf
#include "AbilitySystemGlobals.h"                 // GetAbilitySystemComponentFromActor
#include "Components/BoxComponent.h"              // UBoxComponent
#include "Engine/World.h"                         // GetPlayerControllerIterator, GetTimerManager
#include "GameFramework/Controller.h"             // AController
#include "GameFramework/Pawn.h"                   // APawn
#include "GameFramework/PlayerController.h"       // APlayerController (iterator)
#include "GameplayEffect.h"                       // UGameplayEffect (CDO)
#include "Room/FPSRoom.h"                         // AFPSRoom::GetEntrancePoint
#include "Room/FPSRoomHelpers.h"                  // FPSRoom::IsLivingPawn, TeleportPlayerPawn
#include "TimerManager.h"                         // FTimerManager

namespace
{
	constexpr float PlatformingCheckInterval = 0.2f;
}

AFPSRoomChallenge_Platforming::AFPSRoomChallenge_Platforming()
{
	GoalBox = CreateDefaultSubobject<UBoxComponent>(TEXT("GoalBox"));
	GoalBox->SetupAttachment(RootComponent);
	GoalBox->SetBoxExtent(FVector(200.f, 200.f, 150.f));
	GoalBox->SetRelativeLocation(FVector(0.f, 0.f, 150.f));
	GoalBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);   // a volume test, never in anyone's way
}

void AFPSRoomChallenge_Platforming::OnChallengeStarted(AFPSRoom& Room, bool bElite)
{
	ReachedCheckpoint.Reset();
	FinishedPlayers.Reset();

	FallZ = Room.GetActorLocation().Z - FallDepth;   // relative to the room: rooms sit at any height in the world
	const AActor* Entrance = Room.GetEntrancePoint(0);
	FallbackLocation = Entrance->GetActorLocation();
	FallbackYaw = Entrance->GetActorRotation().Yaw;

	GetWorldTimerManager().SetTimer(CheckTimer, this, &AFPSRoomChallenge_Platforming::CheckPlayers,
		PlatformingCheckInterval, /*bLoop=*/true);
}

void AFPSRoomChallenge_Platforming::OnChallengeEnded()
{
	GetWorldTimerManager().ClearTimer(CheckTimer);
	ReachedCheckpoint.Reset();
	FinishedPlayers.Reset();
}

bool AFPSRoomChallenge_Platforming::IsInGoal(const FVector& Location) const
{
	if (!GoalBox)
		return false;
	// Into the box's own space (handles rotation and scale), then against its unscaled half-size.
	const FVector Local = GoalBox->GetComponentTransform().InverseTransformPosition(Location);
	const FVector Extent = GoalBox->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
}

void AFPSRoomChallenge_Platforming::ReturnToCheckpoint(APawn& Pawn, const AController& Controller)
{
	const int32* Reached = ReachedCheckpoint.Find(TWeakObjectPtr<const AController>(&Controller));
	const AActor* Checkpoint = (Reached && Checkpoints.IsValidIndex(*Reached)) ? Checkpoints[*Reached].Get() : nullptr;

	FPSRoom::TeleportPlayerPawn(Pawn,
		Checkpoint ? Checkpoint->GetActorLocation() : FallbackLocation,
		Checkpoint ? Checkpoint->GetActorRotation().Yaw : FallbackYaw);

	if (FallPenaltyEffect)
	{
		if (UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(&Pawn))
			ASC->ApplyGameplayEffectToSelf(FallPenaltyEffect->GetDefaultObject<UGameplayEffect>(), 1.f, ASC->MakeEffectContext());
	}
}

void AFPSRoomChallenge_Platforming::CheckPlayers()
{
	bool bAnyLiving = false;
	bool bAllFinished = true;

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PlayerController = It->Get();
		APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
		if (!FPSRoom::IsLivingPawn(Pawn))
			continue;   // dead players don't hold the room: they respawn at the entrance
		bAnyLiving = true;

		const TWeakObjectPtr<const AController> PlayerKey(PlayerController);
		const FVector Location = Pawn->GetActorLocation();

		if (Location.Z < FallZ)
		{
			ReturnToCheckpoint(*Pawn, *PlayerController);
		}
		else
		{
			for (int32 Index = 0; Index < Checkpoints.Num(); ++Index)
			{
				const AActor* Checkpoint = Checkpoints[Index];
				if (Checkpoint && FVector::DistSquared(Location, Checkpoint->GetActorLocation()) <= FMath::Square(CheckpointRadius))
				{
					int32& Furthest = ReachedCheckpoint.FindOrAdd(PlayerKey, INDEX_NONE);
					Furthest = FMath::Max(Furthest, Index);   // going back to an earlier one never loses progress
				}
			}
			if (IsInGoal(Location))
				FinishedPlayers.Add(PlayerKey);
		}

		if (!FinishedPlayers.Contains(PlayerKey))
			bAllFinished = false;
	}

	if (bAnyLiving && bAllFinished)
		CompleteChallenge();
}
