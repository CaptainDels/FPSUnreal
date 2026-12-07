#include "Room/FPSRoomChallenge.h"
#include "Components/SceneComponent.h"   // USceneComponent: root

AFPSRoomChallenge::AFPSRoomChallenge()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;   // logic is server-only; clients follow the GameState's room phase
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AFPSRoomChallenge::StartChallenge(AFPSRoom& Room, bool bElite)
{
	if (!HasAuthority() || bRunning)
		return;
	bRunning = true;
	OnChallengeStarted(Room, bElite);
}

void AFPSRoomChallenge::ForceComplete()
{
	CompleteChallenge();
}

void AFPSRoomChallenge::CompleteChallenge()
{
	if (!bRunning)
		return;
	bRunning = false;
	OnChallengeEnded();
	OnCompleted.Broadcast();
}

void AFPSRoomChallenge::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bRunning)
	{
		bRunning = false;
		OnChallengeEnded();   // cleanup only: an unloaded room is not a beaten room
	}
	Super::EndPlay(EndPlayReason);
}
