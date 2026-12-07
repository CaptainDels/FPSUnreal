#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/FPSGameplayAbility_Attack.h"   
#include "GameplayTagContainer.h"                                
#include "Helpers/FPSGameplayTags.h"                             
#include "GameplayAbilitySpecHandle.h"   
#include "GameplayAbilitySpec.h" 
#include "FPSGameplayAbility_Fire.generated.h"

struct FFPSAttackSpec;
struct FFPSHitPayload;
struct FGameplayAbilityActorInfo;
struct FGameplayAttribute;
struct FGameplayEventData;

/** Fires the avatar's attack for AttackSlot (players: their weapon's resolved spec).
 *  Fire rate = weapon FireRate attribute; damage payloads × weapon DamageMultiplier. */
UCLASS()
class FPSGAME_API UFPSGameplayAbility_Fire : public UFPSGameplayAbility_Attack
{
	GENERATED_BODY()

public:
	UFPSGameplayAbility_Fire();

protected:
	virtual const FFPSAttackSpec* GetAttackSpec() const override;
	virtual void OnAttackCommitted(const FGameplayAbilityActorInfo* ActorInfo) override;
	virtual float GetCooldownDurationSeconds(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo) const override;
	virtual float GetPayloadMagnitudeMultiplier(const FFPSHitPayload& Payload) const override;
	virtual float GetProjectileSpeedMultiplier() const override;
	virtual float GetExplosionRadiusMultiplier() const override;
	virtual float GetSpreadMultiplier() const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	
	/** Start reloading by itself when the last round is fired. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Attack")
	bool bAutoReloadWhenEmpty = true;

	/** Which of the avatar's attacks this ability fires. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Attack", meta = (Categories = "Attack"))
	FGameplayTag AttackSlot = TAG_Attack_Primary;
	
	/** After a shot that leaves ammo in the magazine, activate these (e.g. Ability.Action.Rebolt for bolt-action). */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Attack", meta = (Categories = "Ability"))
	FGameplayTagContainer PostFireAbilityTags;

private:
	/** Reads an attribute from our ASC, or DefaultValue if the set isn't there (e.g. an enemy without a weapon set). */
	float GetOwnerAttributeValue(const FGameplayAttribute& Attribute, float DefaultValue) const;
	
	/** Magazine round this activation fires (Ammo - 1 before paying the cost). Same value on client and server. */
	int32 CurrentShotRoundIndex = INDEX_NONE;
	
	/** Extra spread read at the start of this shot (bloom + movement): its whole spread uses it (targeting, server projectile spawn). */
	float ShotExtraSpread = 0.f;
	
	/** The current activation passed its commit (cost + cooldown): only those shots grow the bloom. */
	bool bShotCommitted = false;

};
