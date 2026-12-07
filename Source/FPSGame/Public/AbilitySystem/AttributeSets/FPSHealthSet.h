#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"              // UAttributeSet (base), FGameplayAttributeData / FGameplayAttribute, ATTRIBUTE_ACCESSORS_BASIC
#include "AbilitySystemComponent.h"    // required in the header: the macro's inline Set<Attr>() calls UAbilitySystemComponent::SetNumericAttributeBase
#include "FPSHealthSet.generated.h"

class AActor;
struct FGameplayEffectModCallbackData;
struct FGameplayEffectSpec;
class FLifetimeProperty;

/** Server only: Health just reached 0. Death listens to this. */
DECLARE_MULTICAST_DELEGATE_FourParams(FFPSOutOfHealthDelegate,
	AActor* /*DamageInstigator*/, AActor* /*DamageCauser*/, const FGameplayEffectSpec* /*DamageEffectSpec*/, float /*DamageMagnitude*/);

/** Health of anything that can be damaged: players, enemies, destructibles.
 *  Damage order: TemporaryShield → Shield → Health.
 *  RULE: TemporaryShield and Shield are only changed by INSTANT writes (damage writes their base value). */
UCLASS()
class FPSGAME_API UFPSHealthSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UFPSHealthSet();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Health", ReplicatedUsing = OnRep_Health)
	FGameplayAttributeData Health;
	ATTRIBUTE_ACCESSORS_BASIC(UFPSHealthSet, Health)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Health", ReplicatedUsing = OnRep_MaxHealth)
	FGameplayAttributeData MaxHealth;
	ATTRIBUTE_ACCESSORS_BASIC(UFPSHealthSet, MaxHealth)

	/** Absorbs damage before Health. Instant changes only (see class comment). */
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Health", ReplicatedUsing = OnRep_Shield)
	FGameplayAttributeData Shield;
	ATTRIBUTE_ACCESSORS_BASIC(UFPSHealthSet, Shield)

	/** Absorbs damage before Shield. Granted by temporary buffs, which remove what is left when they end. */
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Health", ReplicatedUsing = OnRep_TemporaryShield)
	FGameplayAttributeData TemporaryShield;
	ATTRIBUTE_ACCESSORS_BASIC(UFPSHealthSet, TemporaryShield)

	/** Damage taken = raw × 100 / (100 + Armor). 100 armor = half damage. Safe to buff with duration effects. */
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Health", ReplicatedUsing = OnRep_Armor)
	FGameplayAttributeData Armor;
	ATTRIBUTE_ACCESSORS_BASIC(UFPSHealthSet, Armor)

	/** Meta attribute: written by UFPSDamageExecution, consumed in PostGameplayEffectExecute. Never replicated, never kept. */
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Meta", meta = (HideFromModifiers))
	FGameplayAttributeData IncomingDamage;
	ATTRIBUTE_ACCESSORS_BASIC(UFPSHealthSet, IncomingDamage)

	mutable FFPSOutOfHealthDelegate OnOutOfHealth;

protected:
	UFUNCTION()
	void OnRep_Health(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_MaxHealth(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_Shield(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_TemporaryShield(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_Armor(const FGameplayAttributeData& OldValue);

private:
	/** Shared by PreAttributeChange and PreAttributeBaseChange so current and base values obey the same limits. */
	void ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const;

	/** Edge detection: OnOutOfHealth fires once per death, not on every hit at 0. */
	bool bOutOfHealth = false;
};
