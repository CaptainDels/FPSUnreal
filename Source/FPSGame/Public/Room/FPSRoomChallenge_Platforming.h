#pragma once

#include "CoreMinimal.h"
#include "Room/FPSRoomChallenge.h"   // AFPSRoomChallenge: base class
#include "Engine/TimerHandle.h"      // FTimerHandle: by-value member
#include "Templates/SubclassOf.h"    // TSubclassOf
#include "FPSRoomChallenge_Platforming.generated.h"

class AController;
class APawn;
class UBoxComponent;
class UGameplayEffect;

/** Reach the goal: every living player has to get into GoalBox once. Falling below the room returns the player
 *  to the last checkpoint they touched (or the room's entrance), with an optional penalty. */
UCLASS()
class FPSGAME_API AFPSRoomChallenge_Platforming : public AFPSRoomChallenge
{
	GENERATED_BODY()

public:
	AFPSRoomChallenge_Platforming();

protected:
	virtual void OnChallengeStarted(AFPSRoom& Room, bool bElite) override;
	virtual void OnChallengeEnded() override;

	/** The finish: move this actor to the goal and size the box. Only a volume test (no collision). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS|Platforming")
	TObjectPtr<UBoxComponent> GoalBox;

	/** Target Points along the course (THIS level), in course order; about 95 cm above the floor like an entrance.
	 *  Coming within CheckpointRadius saves it; a fall returns to the furthest one saved. */
	UPROPERTY(EditInstanceOnly, Category = "FPS|Platforming")
	TArray<TObjectPtr<AActor>> Checkpoints;

	UPROPERTY(EditAnywhere, Category = "FPS|Platforming", meta = (ClampMin = "0", Units = "cm"))
	float CheckpointRadius = 250.f;

	/** A player this far below the room's entrance has fallen. */
	UPROPERTY(EditAnywhere, Category = "FPS|Platforming", meta = (ClampMin = "100", Units = "cm"))
	float FallDepth = 1500.f;

	/** Applied on each fall (e.g. an Instant damage GE). Empty = free retry. */
	UPROPERTY(EditAnywhere, Category = "FPS|Platforming")
	TSubclassOf<UGameplayEffect> FallPenaltyEffect;

private:
	void CheckPlayers();
	bool IsInGoal(const FVector& Location) const;
	void ReturnToCheckpoint(APawn& Pawn, const AController& Controller);

	/** Furthest checkpoint index each player reached. */
	TMap<TWeakObjectPtr<const AController>, int32> ReachedCheckpoint;

	/** Players who got into the goal at least once (dying afterwards doesn't undo it). */
	TSet<TWeakObjectPtr<const AController>> FinishedPlayers;

	float FallZ = 0.f;
	FVector FallbackLocation = FVector::ZeroVector;
	float FallbackYaw = 0.f;
	FTimerHandle CheckTimer;
};
