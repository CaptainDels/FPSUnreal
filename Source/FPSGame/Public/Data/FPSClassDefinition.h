#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"        // UPrimaryDataAsset: base class
#include "Templates/SubclassOf.h"    // TSubclassOf
#include "UObject/SoftObjectPtr.h"   // TSoftObjectPtr
#include "FPSClassDefinition.generated.h"

class AFPSPlayerCharacter;
class UFPSAbilitySet;
class UFPSWeaponDefinition;
class UFPSCharacterAnimationTable;
class UTexture2D;
class UFPSAugmentPool;

/** A playable class: who you are for the whole run (stats, action abilities, movement ability, pawn). */
UCLASS(BlueprintType, Const)
class FPSGAME_API UFPSClassDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display")
	TSoftObjectPtr<UTexture2D> Icon;

	/** Pawn spawned for this class. Empty = the GameMode's DefaultPawnClass. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pawn")
	TSubclassOf<AFPSPlayerCharacter> PawnClass;
	
	/** Arms animations for this class (base pose, grip…), read by the first-person AnimBP. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<const UFPSCharacterAnimationTable> FPSAnimationTable;

	/** Everything the class grants: init stats GE, action abilities, the movement ability.
	 *  Granted once per run on the PlayerState's ASC, so they survive death. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Abilities")
	TArray<TObjectPtr<const UFPSAbilitySet>> AbilitySets;
	
	/** The weapon this class starts every run with. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon")
	TObjectPtr<const UFPSWeaponDefinition> Weapon;
	
	/** Augments this class can be offered after a challenge. The pools merge; an augment listed twice keeps its highest weight. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Augments")
	TArray<TObjectPtr<const UFPSAugmentPool>> AugmentPools;

};
