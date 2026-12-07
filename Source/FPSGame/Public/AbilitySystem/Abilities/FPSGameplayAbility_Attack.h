#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/FPSGameplayAbility.h"       
#include "AbilitySystem/Attack/FPSAttackTypes.h"   
#include "GameplayAbilitySpecHandle.h"              
#include "GameplayAbilitySpec.h"                    
#include "Abilities/GameplayAbilityTargetTypes.h"   
#include "FPSGameplayAbility_Attack.generated.h"

class UFPSDeliveryBase;
struct FGameplayAbilityActorInfo;
struct FGameplayEventData;
struct FHitResult;

/** Performs one attack spec: predicted client targeting, server-validated payloads.
 *  Used directly by enemies and test weapons; player weapons (step 18) override GetAttackSpec(). */
UCLASS()
class FPSGAME_API UFPSGameplayAbility_Attack : public UFPSGameplayAbility
{
	GENERATED_BODY()

public:
	UFPSGameplayAbility_Attack();

protected:
	//~ UGameplayAbility interface
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
	//~ End UGameplayAbility interface
	
	/** Called right after a successful commit (cost + cooldown paid), before targeting. Default: nothing. */
	virtual void OnAttackCommitted(const FGameplayAbilityActorInfo* ActorInfo) {}
	
	/** Server, at hit time: multiplies a payload's magnitude. Default 1; weapons scale damage by DamageMultiplier. */
	virtual float GetPayloadMagnitudeMultiplier(const FFPSHitPayload& Payload) const { return 1.f; }
	
	/** Server, at fire time: scale the projectile delivery's base speed / radius. Default 1; weapons read their attributes. */
	virtual float GetProjectileSpeedMultiplier() const { return 1.f; }
	
	virtual float GetExplosionRadiusMultiplier() const { return 1.f; }
	
	/** Scales the delivery's spread at fire time. Default 1; weapons read their SpreadMultiplier attribute. */
	virtual float GetSpreadMultiplier() const { return 1.f; }

	/** The attack this ability performs. Weapons override this to return their resolved spec. */
	virtual const FFPSAttackSpec* GetAttackSpec() const { return &AttackSpec; }

	UPROPERTY(EditDefaultsOnly, Category = "FPS|Attack")
	FFPSAttackSpec AttackSpec;

private:
	void PerformLocalTargeting();
	
	void OnTargetDataReady(const FGameplayAbilityTargetDataHandle& InData, FGameplayTag ApplicationTag);
	
	bool IsHitAcceptable(const FHitResult& Hit, const UFPSDeliveryBase& Delivery) const;
	
	/** Server: turns the spec's payloads into ready-to-apply specs (magnitude × multiplier), once per shot. */
	TArray<FFPSPreparedPayload> PreparePayloads(const FFPSAttackSpec& Spec) const;
	
	/** Server: the client's aim ray for a projectile shot must start near the shooter. */
	bool IsAimAcceptable(const FHitResult& AimData) const;
	
	/** Applies the spec's SelfEffects to the attacker, predicted with the activation key. */
	void ApplySelfEffects(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) const;


	FDelegateHandle TargetDataDelegateHandle;
};
