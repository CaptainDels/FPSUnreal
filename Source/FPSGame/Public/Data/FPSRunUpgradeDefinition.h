#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"        // UPrimaryDataAsset: base class
#include "Templates/SubclassOf.h"    // TSubclassOf
#include "UObject/SoftObjectPtr.h"   // TSoftObjectPtr
#include "FPSRunUpgradeDefinition.generated.h"

class UFPSAbilitySet;
class UGameplayEffect;
class UTexture2D;

/** How rare an augment is. An offer slot rolls a rarity first (weights on the GameMode's reward component),
 *  then an augment of that rarity. */
UENUM(BlueprintType)
enum class EFPSAugmentRarity : uint8
{
	Common,
	Rare,
	Epic,
	Legendary,
	Count UMETA(Hidden)
};

/** Anything picked up during a run that the loadout owns with stacks: weapon modifiers and items. */
UCLASS(Abstract, BlueprintType, Const)
class FPSGAME_API UFPSRunUpgradeDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display")
	TSoftObjectPtr<UTexture2D> Icon;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display")
	EFPSAugmentRarity Rarity = EFPSAugmentRarity::Common;

	/** 1 = can only be owned once. N = each extra pickup adds a stack, up to N. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stacking", meta = (ClampMin = "1"))
	int32 MaxStacks = 1;

	/** Infinite effects (e.g. MaxHealth +25, FireRate × 1.2). Applied once PER STACK, removed with the upgrade. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats")
	TArray<TSubclassOf<UGameplayEffect>> StatEffects;

	/** Abilities granted once (e.g. procs). Their LEVEL is kept equal to the stack count. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Abilities")
	TObjectPtr<const UFPSAbilitySet> AbilitySet;
};
