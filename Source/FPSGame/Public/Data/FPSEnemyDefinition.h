#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"                      // UPrimaryDataAsset: base class
#include "GameplayTagContainer.h"                  // FGameplayTag: by-value UPROPERTY
#include "Templates/SubclassOf.h"                  // TSubclassOf
#include "AbilitySystem/Attack/FPSAttackTypes.h"   // FFPSAttackSpec: by-value UPROPERTY
#include "FPSEnemyDefinition.generated.h"

class AFPSEnemyCharacter;
class UFPSAbilitySet;
class UStateTree;

/** One attack an enemy can perform, keyed by slot (Attack.Primary, Attack.Secondary…). */
USTRUCT()
struct FPSGAME_API FFPSEnemyAttack
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, Category = "Attack", meta = (Categories = "Attack"))
	FGameplayTag Slot;

	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	FFPSAttackSpec Spec;
};

/** An enemy type: its stats, abilities and attacks. The body (mesh, locomotion) is EnemyClass. */
UCLASS(BlueprintType, Const)
class FPSGAME_API UFPSEnemyDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Server + clients: the attack for a slot, or null. */
	const FFPSAttackSpec* FindAttack(const FGameplayTag& Slot) const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display")
	FText DisplayName;

	/** Body spawned for this enemy (used by the spawn director, step 25). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pawn")
	TSubclassOf<AFPSEnemyCharacter> EnemyClass;

	/** Init stats effect + abilities (attacks, movement…). Same asset type the player classes use. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Abilities")
	TArray<TObjectPtr<const UFPSAbilitySet>> AbilitySets;

	/** What its attack abilities fire, per slot. */
	UPROPERTY(EditDefaultsOnly, Category = "Attacks", meta = (TitleProperty = "Slot"))
	TArray<FFPSEnemyAttack> Attacks;
	
	/** How this enemy thinks. Run by AFPSAIController (StateTree, AI Component schema). Empty = the controller's own tree. */
	UPROPERTY(EditDefaultsOnly, Category = "AI")
	TObjectPtr<UStateTree> Behavior;
	
	/** Center-to-center distance (cm) from which the AI starts attacking. Keep it a little under the attack's reach
	 *  (melee hitscan Range 200 → 180). The "FPS Target" evaluator turns it into bInAttackRange / ChaseAcceptableRadius. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0", Units = "cm"))
	float AttackRange = 180.f;
	
	/** Credits the spawn director pays for one of these. Cheap = early and frequent, expensive = later and rare. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "1"))
	float SpawnCost = 10.f;
	
	/** Spawn this high above the navmesh (0 for walkers; ~400 for flyers so they appear in the air). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "0", Units = "cm"))
	float SpawnHeightOffset = 0.f;
	
	/** ETF every player earns when one of these dies (each with their own gain multiplier). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reward", meta = (ClampMin = "0"))
	float ETFReward = 5.f;
};
