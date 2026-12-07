#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"   // UPrimaryDataAsset: base class
#include "FPSWeaponAnimTable.generated.h"

class UAnimSequenceBase;

/** The weapon mesh's own sequences (magazine, bolt, pump, slide). Played by UFPSWeaponAnimInstance
 *  at the same phase as the arms' action (arms: UFPSCharacterAnimationTable). No montages. */
UCLASS(BlueprintType, Const)
class FPSGAME_API UFPSWeaponAnimTable : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Magazine out / in (arms: ReloadSequence). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reload")
	TObjectPtr<UAnimSequenceBase> ReloadSequence;

	/** Shell by shell (arms: ReloadStart / Loop / End). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reload|Per Round")
	TObjectPtr<UAnimSequenceBase> ReloadStartSequence;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reload|Per Round")
	TObjectPtr<UAnimSequenceBase> ReloadLoopSequence;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reload|Per Round")
	TObjectPtr<UAnimSequenceBase> ReloadEndSequence;

	/** Pump / bolt (arms: RechamberSequence). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rechamber")
	TObjectPtr<UAnimSequenceBase> RechamberSequence;

	/** Played from the start on every shot, at its own speed (slide / bolt carrier cycling). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fire")
	TObjectPtr<UAnimSequenceBase> FireSequence;
};
