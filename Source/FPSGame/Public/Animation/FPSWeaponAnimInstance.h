#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"            // UAnimInstance: base class
#include "Animation/FPSArmAnimInstance.h"      // EFPSArmAction: by-value UPROPERTY
#include "FPSWeaponAnimInstance.generated.h"

class AFPSPlayerCharacter;
class UAnimSequenceBase;
class UFPSWeaponAnimTable;
class UFPSWeaponDefinition;

/**
 * Weapon mesh AnimBP base (use it as the parent of an Animation Blueprint Template: one AnimBP for every weapon).
 * First-person copy: plays the weapon's sequence for the arms' current action, at the same phase, plus a fire
 * sequence restarted on every shot. Game thread only (a few reads per frame). The third-person copy stays at rest (Phase 10).
 */
UCLASS()
class FPSGAME_API UFPSWeaponAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

protected:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	/** Current weapon's animation table (re-read every frame: a class change swaps it). Can be null.
	 *  Bind the evaluators' Sequence pins through it with Property Access (AnimTable → ReloadSequence…). */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Weapon")
	TObjectPtr<const UFPSWeaponAnimTable> AnimTable;

	/** "Blend Poses by EFPSArmAction" → Active Enum Value. None when this weapon has no sequence for the arms' action. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Weapon")
	EFPSArmAction WeaponAction = EFPSArmAction::None;

	/** Explicit time (s) of the action's sequence. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Weapon")
	float ActionTime = 0.f;
	/** Blend Stack → Animation Asset: this weapon's sequence for the arms' action (null = none). */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Weapon")
	TObjectPtr<UAnimSequenceBase> ActionSequence;
	/** Blend Stack → Wanted Play Rate: the arms' speed converted through the phase (lengths may differ). */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Weapon")
	float ActionPlayRate = 1.f;
	/** Blend Stack → Loop. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Weapon")
	bool bActionLoops = false;
	/** "Blend Poses by bool" → Active Value. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Weapon")
	bool bHasAction = false;

	/** A fire sequence is playing ("Blend Poses by bool"). */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Weapon")
	bool bPlayingFire = false;

	/** Explicit time (s) of the fire sequence. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Weapon")
	float FireTime = 0.f;

	/** Weapon shown in the AnimBP editor preview (no character there). */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Weapon|Preview")
	TObjectPtr<const UFPSWeaponDefinition> PreviewWeapon;

private:
	/** This weapon's sequence for an action; null = none. */
	UAnimSequenceBase* GetSequence(EFPSArmAction Action) const;


	UPROPERTY(Transient)
	TObjectPtr<AFPSPlayerCharacter> OwningCharacter;

	/** Time since the last shot (s); large = no fire sequence playing. */
	float FireElapsed = TNumericLimits<float>::Max();
	int32 LastShotCount = 0;
	bool bHasShotCount = false;
};
