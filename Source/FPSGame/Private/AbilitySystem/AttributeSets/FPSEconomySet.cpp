#include "AbilitySystem/AttributeSets/FPSEconomySet.h"

#include "Net/UnrealNetwork.h"   // DOREPLIFETIME_CONDITION_NOTIFY

UFPSEconomySet::UFPSEconomySet()
{
	InitETF(0.f);
	InitETFGainMultiplier(1.f);
}

void UFPSEconomySet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// Everyone sees everyone's wallet (team UI); only the server changes it.
	DOREPLIFETIME_CONDITION_NOTIFY(UFPSEconomySet, ETF,               COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UFPSEconomySet, ETFGainMultiplier, COND_None, REPNOTIFY_Always);
}

void UFPSEconomySet::ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const
{
	if (Attribute == GetETFAttribute() || Attribute == GetETFGainMultiplierAttribute())
		NewValue = FMath::Max(NewValue, 0.f);   // never in debt, never a negative gain
}

void UFPSEconomySet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UFPSEconomySet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UFPSEconomySet::OnRep_ETF(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFPSEconomySet, ETF, OldValue);
}

void UFPSEconomySet::OnRep_ETFGainMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFPSEconomySet, ETFGainMultiplier, OldValue);
}
