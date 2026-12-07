#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"   // UPrimaryDataAsset: base class
#include "FPSCharacterAnimationTable.generated.h"

class UAnimSequenceBase;

/** A class's first-person arm animations. Everything is played by the arms AnimBP itself (no montages). */
UCLASS(BlueprintType, Const)
class FPSGAME_API UFPSCharacterAnimationTable : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Arms at rest holding this class's weapon. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poses")
	TObjectPtr<UAnimSequenceBase> BasePose;

	/** Hands/fingers on the grip; layered over BasePose per bone, weighted by the grip curves. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poses")
	TObjectPtr<UAnimSequenceBase> GripPose;
	
	/** Left arm at rest (relaxed, off the weapon), used during the tactical sprint.
	 *  Only the left arm branch (clavicle_l and below) is taken from it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sprint")
	TObjectPtr<UAnimSequenceBase> TacticalFreeArmPose;

	/** Whole-magazine reload. Play rate is scaled to the ReloadTime attribute. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reload")
	TObjectPtr<UAnimSequenceBase> ReloadSequence;

	/** ReloadStartSequence already inserts the first shell: it then lasts one full ReloadTime (= round 1)
	 *  and each loop is one more round. Off: the start is only the opening, squeezed into the first round. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reload|Per Round")
	bool bReloadStartLoadsRound = true;
	
	/** Shell-by-shell reload (bLoadOneRoundAtATime): start, one loop per round, end. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reload|Per Round")
	TObjectPtr<UAnimSequenceBase> ReloadStartSequence;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reload|Per Round")
	TObjectPtr<UAnimSequenceBase> ReloadLoopSequence;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reload|Per Round")
	TObjectPtr<UAnimSequenceBase> ReloadEndSequence;

	/** Pump / bolt action after a shot (State.Rebolting). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rechamber")
	TObjectPtr<UAnimSequenceBase> RechamberSequence;
	
	// ---------- Blend masks ----------
	/** Blend mask (a skeleton Blend Profile in Blend Mask mode) for actions that don't name their own.
	 *  Bones at 0 keep the Hold Pose; bones at 1 take the action animation. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Blend Masks")
	FName DefaultActionBlendMask = TEXT("BM_Arms_Full");
	/** Per action: None = DefaultActionBlendMask. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Blend Masks")
	FName ReloadBlendMask;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Blend Masks")
	FName ReloadStartBlendMask;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Blend Masks")
	FName ReloadLoopBlendMask;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Blend Masks")
	FName ReloadEndBlendMask;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Blend Masks")
	FName RechamberBlendMask;
	
};
