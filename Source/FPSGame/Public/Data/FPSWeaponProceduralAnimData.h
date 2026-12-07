#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"                  // UPrimaryDataAsset: base class
#include "Animation/FPSWeaponAnimSettings.h"   // FFPSWeaponProceduralAnimSettings: by-value UPROPERTY
#include "FPSWeaponProceduralAnimData.generated.h"

/** How a weapon moves in first person (sway, bob, sprint, recoil, aim) and how it kicks the view. Shareable between weapons. */
UCLASS(BlueprintType, Const)
class FPSGAME_API UFPSWeaponProceduralAnimData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Procedural", meta = (ShowOnlyInnerProperties))
	FFPSWeaponProceduralAnimSettings Settings;
};
