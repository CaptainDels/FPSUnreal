#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"   // AActor: base class
#include "Engine/EngineTypes.h"    // EEndPlayReason
#include "FPSRoomChallenge.generated.h"

class AFPSRoom;

DECLARE_MULTICAST_DELEGATE(FFPSOnChallengeCompleted);

/** What a challenge room asks of the players. Placed by the level designer in the room level and referenced by its
 *  AFPSRoom. Server logic only (every machine has the actor from the level; the result replicates as the room phase). */
UCLASS(Abstract)
class FPSGAME_API AFPSRoomChallenge : public AActor
{
	GENERATED_BODY()

public:
	AFPSRoomChallenge();

	/** Server: the players are in and the door behind them is shut. */
	void StartChallenge(AFPSRoom& Room, bool bElite);

	/** Server: counts it as beaten now (debug skip). */
	void ForceComplete();

	bool IsRunning() const { return bRunning; }

	/** Server: the objective is met. */
	FFPSOnChallengeCompleted OnCompleted;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Subclasses: start the objective (spawning, timers…). */
	virtual void OnChallengeStarted(AFPSRoom& Room, bool bElite) {}

	/** Subclasses: stop and clean up (beaten, skipped, or the room unloads). */
	virtual void OnChallengeEnded() {}

	/** Subclasses call it once the objective is met. */
	void CompleteChallenge();

private:
	bool bRunning = false;
};
