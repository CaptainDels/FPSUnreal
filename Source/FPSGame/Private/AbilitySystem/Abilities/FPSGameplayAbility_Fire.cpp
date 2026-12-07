#include "AbilitySystem/Abilities/FPSGameplayAbility_Fire.h"
#include "Abilities/GameplayAbilityTypes.h"
#include "AbilitySystem/Attack/FPSAttackTypes.h"   
#include "AbilitySystem/AttributeSets/FPSWeaponSet.h"            
#include "AbilitySystemComponent.h"                
#include "Interfaces/FPSCombatInterface.h"         

UFPSGameplayAbility_Fire::UFPSGameplayAbility_Fire()
{
	CooldownTags.AddTag(TAG_Cooldown_Attack_Primary);   // duration comes from FireRate, see below
	CostExemptTags.AddTag(TAG_Status_InfiniteAmmo);
}

const FFPSAttackSpec* UFPSGameplayAbility_Fire::GetAttackSpec() const
{
	if (const IFPSCombatInterface* Combat = GetCombatInterfaceFromActorInfo())
	{
		if (const FFPSAttackSpec* AvatarSpec = Combat->GetAttackSpec(AttackSlot, CurrentShotRoundIndex))
			return AvatarSpec;
	}
	return Super::GetAttackSpec();   // fallback: the spec set on this ability
}

void UFPSGameplayAbility_Fire::OnAttackCommitted(const FGameplayAbilityActorInfo* ActorInfo)
{
	Super::OnAttackCommitted(ActorInfo);
	bShotCommitted = true;   // every machine: this activation is a real shot (bloom grows after it)
	// The shooter's machine (predicted): drives first-person recoil / camera kick with zero latency.
	if (!ActorInfo || !ActorInfo->IsLocallyControlled())
		return;
	if (IFPSCombatInterface* CombatAvatar = Cast<IFPSCombatInterface>(ActorInfo->AvatarActor.Get()))
		CombatAvatar->OnLocalWeaponFired();
}

float UFPSGameplayAbility_Fire::GetOwnerAttributeValue(const FGameplayAttribute& Attribute, float DefaultValue) const
{
	const UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!ASC)
		return DefaultValue;

	bool bFound = false;
	const float Value = ASC->GetGameplayAttributeValue(Attribute, bFound);
	return bFound ? Value : DefaultValue;
}

float UFPSGameplayAbility_Fire::GetCooldownDurationSeconds(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo) const
{
	const float FireRate = GetOwnerAttributeValue(UFPSWeaponSet::GetFireRateAttribute(), 0.f);
	return FireRate > 0.f ? 1.f / FireRate : Super::GetCooldownDurationSeconds(Handle, ActorInfo);
}

float UFPSGameplayAbility_Fire::GetPayloadMagnitudeMultiplier(const FFPSHitPayload& Payload) const
{
	if (!Payload.SetByCallerTag.MatchesTagExact(TAG_SetByCaller_Damage))
		return 1.f;   // only damage scales with the weapon's damage stat
	return GetOwnerAttributeValue(UFPSWeaponSet::GetDamageMultiplierAttribute(), 1.f);
}

float UFPSGameplayAbility_Fire::GetProjectileSpeedMultiplier() const
{
	return GetOwnerAttributeValue(UFPSWeaponSet::GetProjectileSpeedMultiplierAttribute(), 1.f);
}

float UFPSGameplayAbility_Fire::GetExplosionRadiusMultiplier() const
{
	return GetOwnerAttributeValue(UFPSWeaponSet::GetExplosionRadiusMultiplierAttribute(), 1.f);
}

float UFPSGameplayAbility_Fire::GetSpreadMultiplier() const
{
	// Weapon stat (aiming, items…) × this shot's extra spread (bloom + movement), frozen at the start of the shot.
	return GetOwnerAttributeValue(UFPSWeaponSet::GetSpreadMultiplierAttribute(), 1.f) * (1.f + ShotExtraSpread);
}


void UFPSGameplayAbility_Fire::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	// The round about to be fired is the top of the magazine, read BEFORE the cost lowers Ammo.
	CurrentShotRoundIndex = FMath::RoundToInt(GetOwnerAttributeValue(UFPSWeaponSet::GetAmmoAttribute(), 0.f)) - 1;
	// Extra spread: bloom (read before this shot grows it) + movement, frozen for the whole shot
	// (a projectile spawned later on the server uses this same value).
	IFPSCombatInterface* Combat = Cast<IFPSCombatInterface>(ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr);
	ShotExtraSpread = Combat ? Combat->GetSpreadBloom() + Combat->GetMovementSpread() : 0.f;
	bShotCommitted = false;
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);   // commit (cost + cooldown), shoot
	// Every machine running the shot (owning client + server) grows its own bloom: client for hitscan, server for projectiles.
	if (bShotCommitted && Combat)
		Combat->AddSpreadBloom();
	// The shooter's machine decides follow-ups: its Ammo already includes this shot's predicted cost.
	if (!ActorInfo || !ActorInfo->IsLocallyControlled())
		return;
	UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();
	if (!ASC)
		return;
	const bool bMagazineEmpty = GetOwnerAttributeValue(UFPSWeaponSet::GetAmmoAttribute(), 1.f) <= 0.f;
	if (bMagazineEmpty)
	{
		if (bAutoReloadWhenEmpty && !IsCostExempt(ActorInfo))   // free shots: no auto reload
			ASC->TryActivateAbilitiesByTag(FGameplayTagContainer(TAG_Ability_Action_Reload));
	}
	else if (!PostFireAbilityTags.IsEmpty())
	{
		ASC->TryActivateAbilitiesByTag(PostFireAbilityTags);   // pump / rebolt
	}
}

