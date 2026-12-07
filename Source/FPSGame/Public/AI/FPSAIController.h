#pragma once

#include "CoreMinimal.h"
#include "AIController.h"          // AAIController: base class
#include "Engine/TimerHandle.h"    // FTimerHandle: by-value member
#include "GameplayTagContainer.h" 
#include "FPSAIController.generated.h"

class AActor;
class APawn;
class FObjectInitializer;
class UStateTreeAIComponent;
/** Brain of every enemy (server only), Risk of Rain style: always knows where every hostile fighter is,
 *  sticks to one prey until it dies, aims and fires only with a clear Weapon-channel line to it. */
UCLASS()
class FPSGAME_API AFPSAIController : public AAIController
{
	GENERATED_BODY()

public:
	AFPSAIController(const FObjectInitializer& ObjectInitializer);

	/** The prey: chased even without line of sight. Null only when no living hostile exists. */
	AActor* GetTargetActor() const { return TargetActor.Get(); }
	
	/** From the possessed enemy's definition (0 for a pawn without one: never "in range"). */
	float GetAttackRange() const { return AttackRange; }
	
	/** True if a Weapon-channel trace from our eyes reaches the prey right now (we can shoot it). */
	bool IsTargetVisible() const { return bTargetVisible; }
	
	/** Skips turning toward the focus while the pawn has a RotationBlockedTags tag (stun): body and aim freeze. */
	virtual void UpdateControlRotation(float DeltaTime, bool bUpdatePawn = true) override;

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void UpdateTarget();
	void ResetTarget();
	
	/** Alive, still in the world, and hostile to our pawn (team attitude). */
	bool IsValidTarget(const AActor* Candidate) const;
	
	/** Nearest valid target among every fighter in the ASC registry. */
	AActor* FindNearestTarget() const;
	
	/** Weapon-channel trace from our eyes; another fighter in the way also blocks (no friendly fire). */
	bool HasLineOfSight(const AActor* Target) const;

	UPROPERTY(VisibleAnywhere, Category = "FPS|AI")
	TObjectPtr<UStateTreeAIComponent> StateTreeComponent;
	
	/** While the pawn has any of these, it stops turning toward its focus and its aim freezes.
	 *  Rooted is deliberately NOT here: a rooted enemy can't move but still turns and shoots. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|AI")
	FGameplayTagContainer RotationBlockedTags;

	/** Seconds between target re-evaluations. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|AI", meta = (ClampMin = "0.05", Units = "s"))
	float TargetUpdateInterval = 0.2f;

	TWeakObjectPtr<AActor> TargetActor;
	bool bTargetVisible = false;
	float AttackRange = 0.f;
	FTimerHandle TargetUpdateTimerHandle;
};
