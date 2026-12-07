#include "Room/FPSShopTerminal.h"
#include "Components/SceneComponent.h"   // USceneComponent: root
#include "Engine/World.h"                // UWorld
#include "EngineUtils.h"                 // TActorIterator

AFPSShopTerminal::AFPSShopTerminal()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

const AFPSShopTerminal* AFPSShopTerminal::FindNearby(const UWorld* World, const FVector& Location)
{
	if (!World)
		return nullptr;
	for (TActorIterator<AFPSShopTerminal> It(World); It; ++It)
	{
		const AFPSShopTerminal* Terminal = *It;
		if (Terminal && FVector::DistSquared(Location, Terminal->GetActorLocation()) <= FMath::Square(Terminal->InteractRadius))
			return Terminal;
	}
	return nullptr;
}
