#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"   // UPrimaryDataAsset: base class
#include "FPSAugmentPool.generated.h"

class UFPSRunUpgradeDefinition;

USTRUCT()
struct FPSGAME_API FFPSAugmentPoolEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Augment")
	TObjectPtr<const UFPSRunUpgradeDefinition> Augment;

	/** Relative chance among the augments of the same rarity. */
	UPROPERTY(EditAnywhere, Category = "Augment", meta = (ClampMin = "0"))
	float Weight = 1.f;
};

/** A curated list of augments. A class lists several (e.g. "shared by every class" + "this class only"). */
UCLASS(BlueprintType, Const)
class FPSGAME_API UFPSAugmentPool : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category = "Augments", meta = (TitleProperty = "Augment"))
	TArray<FFPSAugmentPoolEntry> Entries;
};
