#include "AbilitySystem/FPSAbilitySystemRegistry.h"

#include "Component/FPSAbilitySystemComponent.h"   // UFPSAbilitySystemComponent

void UFPSAbilitySystemRegistry::Register(UFPSAbilitySystemComponent* ASC)
{
	if (ASC)
		Components.AddUnique(ASC);
}

void UFPSAbilitySystemRegistry::Unregister(UFPSAbilitySystemComponent* ASC)
{
	Components.RemoveAll([ASC](const TWeakObjectPtr<UFPSAbilitySystemComponent>& Entry) { return !Entry.IsValid() || Entry.Get() == ASC; });
}

void UFPSAbilitySystemRegistry::GetAll(TArray<UFPSAbilitySystemComponent*>& OutComponents) const
{
	OutComponents.Reset(Components.Num());
	for (const TWeakObjectPtr<UFPSAbilitySystemComponent>& Entry : Components)
	{
		if (UFPSAbilitySystemComponent* ASC = Entry.Get())
			OutComponents.Add(ASC);
	}
}
