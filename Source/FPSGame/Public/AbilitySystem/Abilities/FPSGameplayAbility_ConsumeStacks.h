#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/FPSGameplayAbility.h"   // UFPSGameplayAbility: base class
#include "GameplayTagContainer.h"               // FGameplayTag: by-value UPROPERTY
#include "GameplayAbilitySpecHandle.h"          // FGameplayAbilitySpecHandle
#include "ScalableFloat.h"                      // FScalableFloat: by-value UPROPERTY
#include "Templates/SubclassOf.h"               // TSubclassOf
#include "Helpers/FPSGameplayTags.h"            // TAG_SetByCaller_Damage (default value)
#include "FPSGameplayAbility_ConsumeStacks.generated.h"

class UAbilitySystemComponent;
class UGameplayEffect;
struct FGameplayAbilityActivationInfo;
struct FGameplayAbilityActorInfo;
struct FGameplayEventData;

/** "Detonate your marks": on every target in the world carrying OUR stacks of StackEffect,
 *  applies PerStackEffect with magnitude = MagnitudePerStack × stacks, then removes the stacks.
 *  Activation is predicted (cooldown on press); finding targets and applying damage is server work. */
UCLASS()
class FPSGAME_API UFPSGameplayAbility_ConsumeStacks : public UFPSGameplayAbility
{
	GENERATED_BODY()

public:
	UFPSGameplayAbility_ConsumeStacks();

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	/** The stacking mark to look for (GE_Stake). Must grant RequiredTargetTag. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Consume Stacks")
	TSubclassOf<UGameplayEffect> StackEffect;

	/** Cheap pre-filter: targets without this tag are skipped before any effect query. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Consume Stacks")
	FGameplayTag RequiredTargetTag = TAG_Status_Staked;

	/** Applied once per target (GE_Damage). */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Consume Stacks")
	TSubclassOf<UGameplayEffect> PerStackEffect;

	UPROPERTY(EditDefaultsOnly, Category = "FPS|Consume Stacks", meta = (Categories = "SetByCaller"))
	FGameplayTag SetByCallerTag = TAG_SetByCaller_Damage;

	/** Flat value per stack (scales with ability level). Total = this × stacks on that target. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Consume Stacks")
	FScalableFloat MagnitudePerStack = FScalableFloat(15.f);

	/** Remove the consumed stacks (detonation). Off = "read" the stacks without using them up. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Consume Stacks")
	bool bRemoveStacks = true;

private:
	/** Server: finds every target with our stacks, applies the effect, removes the stacks. Returns targets affected. */
	int32 ConsumeStacksOnServer();
};
