#pragma once

#include "CoreMinimal.h"
#include "Room/FPSRoomChallenge.h"               // AFPSRoomChallenge: base class
#include "Component/FPSSpawnDirectorComponent.h"      // FFPSEncounterSettings: by-value UPROPERTY
#include "FPSRoomChallenge_Combat.generated.h"

class AActor;

/** Clear the room: the GameMode's spawn director runs this room's encounter (fixed budget), done when it is cleared. */
UCLASS()
class FPSGAME_API AFPSRoomChallenge_Combat : public AFPSRoomChallenge
{
	GENERATED_BODY()

protected:
	virtual void OnChallengeStarted(AFPSRoom& Room, bool bElite) override;
	virtual void OnChallengeEnded() override;

	UPROPERTY(EditAnywhere, Category = "FPS|Combat")
	FFPSEncounterSettings Encounter;

	/** Elite version: budget × this (the elite effects themselves are set on the spawn director). */
	UPROPERTY(EditAnywhere, Category = "FPS|Combat", meta = (ClampMin = "1"))
	float EliteBudgetMultiplier = 1.5f;

	/** Optional: waves appear around these (Target Points placed in THIS level). Empty = near a living player. */
	UPROPERTY(EditInstanceOnly, Category = "FPS|Combat")
	TArray<TObjectPtr<AActor>> SpawnPoints;

private:
	void HandleEncounterCleared();
	UFPSSpawnDirectorComponent* GetSpawnDirector() const;

	FDelegateHandle ClearedHandle;
};
