#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/FPSGameplayAbility.h"   // UFPSGameplayAbility: base class
#include "ActiveGameplayEffectHandle.h"         // FActiveGameplayEffectHandle: by-value member
#include "AttributeSet.h"                       // FGameplayAttribute: by-value member
#include "GameplayAbilitySpecHandle.h"          // FGameplayAbilitySpecHandle
#include "Templates/SubclassOf.h"               // TSubclassOf
#include "FPSGameplayAbility_SelfBuff.generated.h"

class UGameplayEffect;
struct FGameplayAbilityActivationInfo;
struct FGameplayAbilityActorInfo;
struct FGameplayEventData;
struct FGameplayEffectSpec;

/** Timed buff on yourself. Every BuffEffects entry lasts exactly BuffDuration:
 *  - Infinite / Has Duration effects are removed when the buff ends (stat bonuses: GE_Fortify_Armor).
 *  - Instant effects are temporary GRANTS: what is left of each Add (Base) amount is removed when the buff ends
 *    (consumable pools: GE_Fortify_Shield → TemporaryShield). Never more than was granted, never below 0.
 *  Only the server ends it (it owns the grant removal). */
UCLASS()
class FPSGAME_API UFPSGameplayAbility_SelfBuff : public UFPSGameplayAbility
{
	GENERATED_BODY()

public:
	UFPSGameplayAbility_SelfBuff();

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	/** Everything the buff gives. See the class comment for how Instant vs non-Instant entries end. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Buff")
	TArray<TSubclassOf<UGameplayEffect>> BuffEffects;

	UPROPERTY(EditDefaultsOnly, Category = "FPS|Buff", meta = (ClampMin = "0.1", Units = "s"))
	float BuffDuration = 6.f;
	
	/** On: the cooldown starts when the buff ends instead of at activation
	 *  (the ability stays active during the buff, so it can't be recast meanwhile). */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Buff")
	bool bCooldownStartsOnBuffEnd = false;

private:
	UFUNCTION()
	void OnBuffFinished();

	/** Server: remembers how much each Add (Base) modifier of an Instant buff effect grants. */
	void RecordInstantGrants(FGameplayEffectSpec& Spec);

	/** Non-instant buff effects, removed by handle at the end. */
	TArray<FActiveGameplayEffectHandle> BuffEffectHandles;

	/** Server: attribute → amount granted by Instant buff effects in this activation. */
	TArray<TPair<FGameplayAttribute, float>> InstantGrants;
	
	/** This activation was committed: only then does a deferred cooldown apply at the end. */
	bool bBuffCommitted = false;
};
