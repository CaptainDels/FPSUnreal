#include "AbilitySystem/AttributeSets/FPSWeaponSet.h"
#include "Net/UnrealNetwork.h" 

UFPSWeaponSet::UFPSWeaponSet()
{
	InitFireRate(5.f);
	InitDamageMultiplier(1.f);
	InitMagazineSize(30.f);
	InitAmmo(30.f);
	InitReloadTime(1.5f);
	InitProjectileSpeedMultiplier(1.f);
	InitExplosionRadiusMultiplier(1.f);
	InitSpreadMultiplier(1.f);
}

void UFPSWeaponSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UFPSWeaponSet, FireRate,         COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UFPSWeaponSet, DamageMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UFPSWeaponSet, MagazineSize,     COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UFPSWeaponSet, Ammo,             COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UFPSWeaponSet, ReloadTime,       COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UFPSWeaponSet, ProjectileSpeedMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UFPSWeaponSet, ExplosionRadiusMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UFPSWeaponSet, SpreadMultiplier, COND_None, REPNOTIFY_Always);
}

void UFPSWeaponSet::ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const
{
	if (Attribute == GetFireRateAttribute())
		NewValue = FMath::Max(NewValue, 0.1f);            // never divide by ~0 for the cooldown
	else if (Attribute == GetDamageMultiplierAttribute())
		NewValue = FMath::Max(NewValue, 0.f);
	else if (Attribute == GetMagazineSizeAttribute())
		NewValue = FMath::Max(NewValue, 1.f);
	else if (Attribute == GetAmmoAttribute())
		NewValue = FMath::Clamp(NewValue, 0.f, GetMagazineSize());
	else if (Attribute == GetReloadTimeAttribute())
		NewValue = FMath::Max(NewValue, 0.05f);
	else if (Attribute == GetProjectileSpeedMultiplierAttribute())
		NewValue = FMath::Max(NewValue, 0.1f);   // a projectile must still move
	else if (Attribute == GetExplosionRadiusMultiplierAttribute())
		NewValue = FMath::Max(NewValue, 0.f);    // 0 = direct hit only
	else if (Attribute == GetSpreadMultiplierAttribute())
		NewValue = FMath::Max(NewValue, 0.f);   // 0 = perfectly accurate
}

void UFPSWeaponSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UFPSWeaponSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UFPSWeaponSet::OnRep_FireRate(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFPSWeaponSet, FireRate, OldValue);
}

void UFPSWeaponSet::OnRep_DamageMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFPSWeaponSet, DamageMultiplier, OldValue);
}

void UFPSWeaponSet::OnRep_MagazineSize(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFPSWeaponSet, MagazineSize, OldValue);
}

void UFPSWeaponSet::OnRep_Ammo(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFPSWeaponSet, Ammo, OldValue);
}

void UFPSWeaponSet::OnRep_ReloadTime(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFPSWeaponSet, ReloadTime, OldValue);
}

void UFPSWeaponSet::OnRep_ProjectileSpeedMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFPSWeaponSet, ProjectileSpeedMultiplier, OldValue);
}

void UFPSWeaponSet::OnRep_ExplosionRadiusMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFPSWeaponSet, ExplosionRadiusMultiplier, OldValue);
}

void UFPSWeaponSet::OnRep_SpreadMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFPSWeaponSet, SpreadMultiplier, OldValue);
}

