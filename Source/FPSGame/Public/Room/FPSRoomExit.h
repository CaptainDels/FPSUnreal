#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"   // AActor: base class
#include "FPSRoomExit.generated.h"

class UArrowComponent;

/** Placed by the level designer in each exit doorway of a room (floor centre, in the wall's plane, +X OUT of the room).
 *  The next room's level origin is attached here, and the run director spawns the door on it. */
UCLASS()
class FPSGAME_API AFPSRoomExit : public AActor
{
	GENERATED_BODY()

public:
	AFPSRoomExit();

	/** Where the next room's origin goes: this location, yaw only (rooms are never tilted). */
	FTransform GetConnectionTransform() const;

#if WITH_EDITORONLY_DATA
private:
	/** Shows which way the next room will extend. */
	UPROPERTY()
	TObjectPtr<UArrowComponent> Arrow;
#endif
};
