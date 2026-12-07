#include "Room/FPSRoomEvent.h"
#include "Components/SceneComponent.h"     // USceneComponent: root
#include "Engine/World.h"                  // UWorld
#include "EngineUtils.h"                   // TActorIterator
#include "GameFramework/Pawn.h"            // APawn::GetActorLocation
#include "GameFramework/PlayerController.h"// APlayerController::GetPawn
#include "Net/UnrealNetwork.h"             // DOREPLIFETIME
#include "Room/FPSRoomHelpers.h"           // FPSRoom::IsLivingPawn

AFPSRoomEvent::AFPSRoomEvent()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;       // its state (active, per-player records) is shown on every machine
	bAlwaysRelevant = true;   // few actors; the window must be right the moment a player walks up
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AFPSRoomEvent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPSRoomEvent, bActive);
}

void AFPSRoomEvent::StartEvent()
{
	if (!HasAuthority() || bActive)
		return;
	bActive = true;
	OnEventStarted();
}

void AFPSRoomEvent::EndEvent()
{
	if (!HasAuthority() || !bActive)
		return;
	bActive = false;
	OnEventEnded();
}

bool AFPSRoomEvent::IsInRange(const FVector& Location) const
{
	return FVector::DistSquared(Location, GetActorLocation()) <= FMath::Square(InteractRadius);
}

AFPSRoomEvent* AFPSRoomEvent::FindNearby(const UWorld* World, const FVector& Location)
{
	if (!World)
		return nullptr;
	for (TActorIterator<AFPSRoomEvent> It(World); It; ++It)
	{
		AFPSRoomEvent* Event = *It;
		if (Event && Event->IsEventActive() && Event->IsInRange(Location))
			return Event;
	}
	return nullptr;
}

bool AFPSRoomEvent::CanPlayerAct(const APlayerController& Player) const
{
	const APawn* Pawn = Player.GetPawn();
	return bActive && FPSRoom::IsLivingPawn(Pawn) && IsInRange(Pawn->GetActorLocation());
}
