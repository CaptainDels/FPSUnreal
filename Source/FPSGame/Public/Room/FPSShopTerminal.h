#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"   // AActor: base class
#include "FPSShopTerminal.generated.h"

/** Placed in a shop room level (give it a mesh in a Blueprint child). A player within InteractRadius gets the shop
 *  window, and the server only accepts purchases from there. Every machine has it from the level: no replication. */
UCLASS()
class FPSGAME_API AFPSShopTerminal : public AActor
{
	GENERATED_BODY()

public:
	AFPSShopTerminal();

	/** The first terminal whose InteractRadius contains Location, or null. Any machine. */
	static const AFPSShopTerminal* FindNearby(const UWorld* World, const FVector& Location);

protected:
	UPROPERTY(EditAnywhere, Category = "FPS|Shop", meta = (ClampMin = "50", Units = "cm"))
	float InteractRadius = 300.f;
};
