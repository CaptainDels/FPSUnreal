#include "AbilitySystem/AttributeSets/FPSEnergySet.h"

#include "GameplayEffectTypes.h"   // EGameplayModOp
#include "Net/UnrealNetwork.h"     // DOREPLIFETIME_CONDITION_NOTIFY

UFPSEnergySet::UFPSEnergySet()
{
	InitEnergy(0.f);
	InitMaxEnergy(0.f);
}

void UFPSEnergySet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION_NOTIFY(UFPSEnergySet, Energy,    COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UFPSEnergySet, MaxEnergy, COND_None, REPNOTIFY_Always);
}

void UFPSEnergySet::ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const
{
	if (Attribute == GetEnergyAttribute())
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxEnergy());
	else if (Attribute == GetMaxEnergyAttribute())
		NewValue = FMath::Max(NewValue, 0.f);
}

void UFPSEnergySet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UFPSEnergySet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UFPSEnergySet::PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue)
{
	Super::PostAttributeChange(Attribute, OldValue, NewValue);

	// MaxEnergy dropped below Energy: pull Energy down (server; clients get it by replication).
	if (Attribute == GetMaxEnergyAttribute() && GetEnergy() > NewValue)
	{
		UAbilitySystemComponent* ASC = GetOwningAbilitySystemComponent();
		if (ASC && ASC->IsOwnerActorAuthoritative())
			ASC->ApplyModToAttribute(GetEnergyAttribute(), EGameplayModOp::Override, NewValue);
	}
}

void UFPSEnergySet::OnRep_Energy(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFPSEnergySet, Energy, OldValue);
}

void UFPSEnergySet::OnRep_MaxEnergy(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFPSEnergySet, MaxEnergy, OldValue);
}
