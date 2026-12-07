#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"              // UAttributeSet (base), FGameplayAttributeData, ATTRIBUTE_ACCESSORS_BASIC
#include "AbilitySystemComponent.h"    // required in the header: the macro's inline Set<Attr>() calls UAbilitySystemComponent
#include "FPSEnergySet.generated.h"

class FLifetimeProperty;

/** A class resource spent by abilities (the Falcon's jetpack fuel). Classes without one keep MaxEnergy 0.
 *  RULE: change Energy with Instant or periodic effects (both write the base value), like Shield. */
UCLASS()
class FPSGAME_API UFPSEnergySet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UFPSEnergySet();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Energy", ReplicatedUsing = OnRep_Energy)
	FGameplayAttributeData Energy;
	ATTRIBUTE_ACCESSORS_BASIC(UFPSEnergySet, Energy)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Energy", ReplicatedUsing = OnRep_MaxEnergy)
	FGameplayAttributeData MaxEnergy;
	ATTRIBUTE_ACCESSORS_BASIC(UFPSEnergySet, MaxEnergy)

protected:
	UFUNCTION()
	void OnRep_Energy(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_MaxEnergy(const FGameplayAttributeData& OldValue);

private:
	void ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const;
};
