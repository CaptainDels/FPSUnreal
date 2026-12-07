#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/FPSGameplayAbility.h"   // UFPSGameplayAbility: base class
#include "ActiveGameplayEffectHandle.h"         // FActiveGameplayEffectHandle: by-value member
#include "GameplayAbilitySpecHandle.h"          // FGameplayAbilitySpecHandle: by-value parameter
#include "GameplayAbilitySpec.h"                // FGameplayAbilityActivationInfo: by-value parameter
#include "Templates/SubclassOf.h"               // TSubclassOf
#include "FPSGameplayAbility_Aim.generated.h"

class UGameplayEffect;
struct FGameplayAbilityActorInfo;
struct FGameplayEventData;

/** Hold to aim. Grants State.Aiming (which ends Sprint) and applies AimingEffect while held. */
UCLASS()
class FPSGAME_API UFPSGameplayAbility_Aim : public UFPSGameplayAbility
{
	GENERATED_BODY()

public:
	UFPSGameplayAbility_Aim();

protected:
	//~ UGameplayAbility interface
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
	//~ End UGameplayAbility interface

private:
	/** Infinite effect applied while aiming (e.g. GE_Aiming: MoveSpeedMultiplier × 0.6). Optional. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Aim")
	TSubclassOf<UGameplayEffect> AimingEffect;

	/** The applied AimingEffect, so EndAbility removes exactly that one. */
	FActiveGameplayEffectHandle AimingEffectHandle;
};
