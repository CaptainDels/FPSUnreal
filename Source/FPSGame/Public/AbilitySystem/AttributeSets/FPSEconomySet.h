#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"              // UAttributeSet (base), FGameplayAttributeData, ATTRIBUTE_ACCESSORS_BASIC
#include "AbilitySystemComponent.h"    // required in the header: the macro's inline Set<Attr>() calls UAbilitySystemComponent
#include "FPSEconomySet.generated.h"

class FLifetimeProperty;

/** The player's money (ETF) and how much of it they earn. On the PlayerState's ASC, kept for the whole run.
 *  RULE: change ETF through FPSEconomy (server, base value), never with duration effects (they would give it back). */
UCLASS()
class FPSGAME_API UFPSEconomySet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UFPSEconomySet();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Economy", ReplicatedUsing = OnRep_ETF)
	FGameplayAttributeData ETF;
	ATTRIBUTE_ACCESSORS_BASIC(UFPSEconomySet, ETF)

	/** Every ETF gain × this (an item "+20 % ETF" = an Infinite GE adding 0.2). */
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Economy", ReplicatedUsing = OnRep_ETFGainMultiplier)
	FGameplayAttributeData ETFGainMultiplier;
	ATTRIBUTE_ACCESSORS_BASIC(UFPSEconomySet, ETFGainMultiplier)

protected:
	UFUNCTION()
	void OnRep_ETF(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_ETFGainMultiplier(const FGameplayAttributeData& OldValue);

private:
	void ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const;
};
