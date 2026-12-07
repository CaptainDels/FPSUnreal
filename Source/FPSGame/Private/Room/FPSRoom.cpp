#include "Room/FPSRoom.h"
#include "Components/ArrowComponent.h"        // UArrowComponent (editor arrow)
#include "Components/SceneComponent.h"        // USceneComponent: root
#include "Engine/World.h"                     // UWorld::GetSubsystem
#include "Room/FPSRoomChallenge.h"            // AFPSRoomChallenge (TObjectPtr member)
#include "Room/FPSRoomExit.h"                 // AFPSRoomExit (TObjectPtr array element)
#include "Room/FPSRoomStreamingSubsystem.h"   // FindRoomForLevel
#include "Room/FPSRoomTypes.h"                // FFPSRoomInstance::bElite

AFPSRoom::AFPSRoom()
{
	PrimaryActorTick.bCanEverTick = false;
	// Every machine has its own copy from the level; shared room state goes through the GameState.
	bReplicates = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

#if WITH_EDITORONLY_DATA
	Arrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("Arrow"));
	if (Arrow)
	{
		Arrow->SetupAttachment(RootComponent);
		Arrow->ArrowColor = FColor::Cyan;
		Arrow->ArrowSize = 3.f;
	}
#endif
}

void AFPSRoom::BeginPlay()
{
	Super::BeginPlay();
	// Every machine, as the level is added to the world: elite or not comes with the streamed instance
	// (the persistent map's hub has no instance: never elite).
	const UWorld* World = GetWorld();
	const UFPSRoomStreamingSubsystem* RoomStreaming = World ? World->GetSubsystem<UFPSRoomStreamingSubsystem>() : nullptr;
	const FFPSRoomInstance* Instance = RoomStreaming ? RoomStreaming->FindRoomForLevel(GetLevel()) : nullptr;
	bElite = Instance && Instance->bElite;
	ApplyEliteState();
}

void AFPSRoom::ApplyEliteState()
{
	for (const TObjectPtr<AActor>& Actor : EliteOnlyActors)
	{
		if (!Actor)
			continue;
		Actor->SetActorHiddenInGame(!bElite);
		Actor->SetActorEnableCollision(bElite);
	}
}

AActor* AFPSRoom::GetEntrancePoint(int32 PlayerIndex)
{
	TArray<AActor*, TInlineAllocator<4>> ValidPoints;
	for (const TObjectPtr<AActor>& Point : EntrancePoints)
	{
		if (Point)
			ValidPoints.Add(Point);
	}
	if (ValidPoints.IsEmpty())
		return this;
	return ValidPoints[FMath::Abs(PlayerIndex) % ValidPoints.Num()];
}
