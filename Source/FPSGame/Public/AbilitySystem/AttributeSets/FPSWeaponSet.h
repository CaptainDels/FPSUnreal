#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"             
#include "AbilitySystemComponent.h"  
#include "FPSWeaponSet.generated.h"

class FLifetimeProperty;

/** Stats of the equipped weapon. Base values come from the weapon's stats init effect; modifiers change them during the run. */
UCLASS()
class FPSGAME_API UFPSWeaponSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UFPSWeaponSet();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;

	/** Shots per second (the fire cooldown is 1 / FireRate). */
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Weapon", ReplicatedUsing = OnRep_FireRate)
	FGameplayAttributeData FireRate;
	ATTRIBUTE_ACCESSORS_BASIC(UFPSWeaponSet, FireRate)

	/** Multiplies the weapon's SetByCaller.Damage payloads. 1 = base damage. */
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Weapon", ReplicatedUsing = OnRep_DamageMultiplier)
	FGameplayAttributeData DamageMultiplier;
	ATTRIBUTE_ACCESSORS_BASIC(UFPSWeaponSet, DamageMultiplier)

	/** Rounds per magazine (used from step 18b). */
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Weapon", ReplicatedUsing = OnRep_MagazineSize)
	FGameplayAttributeData MagazineSize;
	ATTRIBUTE_ACCESSORS_BASIC(UFPSWeaponSet, MagazineSize)

	/** Rounds left in the magazine (used from step 18b). */
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Weapon", ReplicatedUsing = OnRep_Ammo)
	FGameplayAttributeData Ammo;
	ATTRIBUTE_ACCESSORS_BASIC(UFPSWeaponSet, Ammo)

	/** Seconds to reload (used from step 18b). */
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Weapon", ReplicatedUsing = OnRep_ReloadTime)
	FGameplayAttributeData ReloadTime;
	ATTRIBUTE_ACCESSORS_BASIC(UFPSWeaponSet, ReloadTime)
	
	/** Multiplies the projectile delivery's base speed. 1 = base. */
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Weapon", ReplicatedUsing = OnRep_ProjectileSpeedMultiplier)
	FGameplayAttributeData ProjectileSpeedMultiplier;
	ATTRIBUTE_ACCESSORS_BASIC(UFPSWeaponSet, ProjectileSpeedMultiplier)
	
	/** Multiplies the projectile delivery's base explosion radius. 1 = base. */
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Weapon", ReplicatedUsing = OnRep_ExplosionRadiusMultiplier)
	FGameplayAttributeData ExplosionRadiusMultiplier;
	ATTRIBUTE_ACCESSORS_BASIC(UFPSWeaponSet, ExplosionRadiusMultiplier)
	
	/** Multiplies the delivery's SpreadAngle (aiming, accuracy items). 1 = base, 0 = perfectly accurate. */
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Weapon", ReplicatedUsing = OnRep_SpreadMultiplier)
	FGameplayAttributeData SpreadMultiplier;
	ATTRIBUTE_ACCESSORS_BASIC(UFPSWeaponSet, SpreadMultiplier)

protected:
	UFUNCTION()
	void OnRep_FireRate(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_DamageMultiplier(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_MagazineSize(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_Ammo(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_ReloadTime(const FGameplayAttributeData& OldValue);
	
	UFUNCTION()
	void OnRep_ProjectileSpeedMultiplier(const FGameplayAttributeData& OldValue);
	
	UFUNCTION()
	void OnRep_ExplosionRadiusMultiplier(const FGameplayAttributeData& OldValue);
	
	UFUNCTION()
	void OnRep_SpreadMultiplier(const FGameplayAttributeData& OldValue);

private:
	void ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const;
};
