#include "Component/FPSAbilitySystemComponent.h"
#include "GameplayTagContainer.h"                  
#include "GameplayAbilitySpec.h"                   
#include "GameplayAbilitySpecHandle.h"            
#include "AbilitySystem/FPSGameplayAbility.h"               
#include "Abilities/GameplayAbility.h"      
#include "AbilitySystem/FPSAbilitySystemRegistry.h"
#include "Abilities/GameplayAbilityTargetTypes.h"

UFPSAbilitySystemComponent::UFPSAbilitySystemComponent()
{
	SetIsReplicatedByDefault(true);
}

void UFPSAbilitySystemComponent::BeginPlay()
{
	Super::BeginPlay();
	if (UWorld* World = GetWorld())
	{
		if (UFPSAbilitySystemRegistry* Registry = World->GetSubsystem<UFPSAbilitySystemRegistry>())
			Registry->Register(this);
	}
}
void UFPSAbilitySystemComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (UFPSAbilitySystemRegistry* Registry = World->GetSubsystem<UFPSAbilitySystemRegistry>())
			Registry->Unregister(this);
	}
	Super::EndPlay(EndPlayReason);
}

void UFPSAbilitySystemComponent::AbilityInputTagPressed(const FGameplayTag& InputTag)
{
	if (!InputTag.IsValid()) return;
	HeldInputTags.AddTag(InputTag);
	TArray<FGameplayAbilitySpecHandle, TInlineAllocator<4>> ToActivate;
	{
		ABILITYLIST_SCOPE_LOCK();
		for (FGameplayAbilitySpec& Spec : GetActivatableAbilities())
		{
			if (!Spec.Ability || !Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag))
				continue;
			AbilitySpecInputPressed(Spec);
			if (Spec.IsActive())
			{
				if (const UGameplayAbility* Instance = Spec.GetPrimaryInstance())
				{
					InvokeReplicatedEvent(EAbilityGenericReplicatedEvent::InputPressed, Spec.Handle,
						Instance->GetCurrentActivationInfo().GetActivationPredictionKey());
				}
			}
			else
			{
				ToActivate.Add(Spec.Handle);
			}
		}
	}
	for (const FGameplayAbilitySpecHandle& Handle : ToActivate) 
		TryActivateAbility(Handle);
}

void UFPSAbilitySystemComponent::AbilityInputTagReleased(const FGameplayTag& InputTag)
{
	if (!InputTag.IsValid()) return;
	HeldInputTags.RemoveTag(InputTag);
	ABILITYLIST_SCOPE_LOCK()
	for (FGameplayAbilitySpec& Spec : GetActivatableAbilities())
	{
		if (!Spec.Ability || !Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag))
			continue;
		AbilitySpecInputReleased(Spec);
		if (Spec.IsActive())
		{
			if (const UGameplayAbility* Instance = Spec.GetPrimaryInstance())
			{
				InvokeReplicatedEvent(EAbilityGenericReplicatedEvent::InputReleased, Spec.Handle,
					Instance->GetCurrentActivationInfo().GetActivationPredictionKey());
			}
		}
	}
}

void UFPSAbilitySystemComponent::ProcessHeldAbilityInput()
{
	if (HeldInputTags.IsEmpty())
		return;
	TArray<FGameplayAbilitySpecHandle, TInlineAllocator<4>> ToActivate;
	{
		ABILITYLIST_SCOPE_LOCK();
		for (const FGameplayAbilitySpec& Spec : GetActivatableAbilities())
		{
			const UFPSGameplayAbility* FPSAbility = Cast<UFPSGameplayAbility>(Spec.Ability);
			if (!FPSAbility || Spec.IsActive())
				continue;
			if (FPSAbility->GetActivationPolicy() != EFPSAbilityActivationPolicy::RepeatWhileHeld)
				continue;
			if (Spec.GetDynamicSpecSourceTags().HasAnyExact(HeldInputTags))
				ToActivate.Add(Spec.Handle);
		}
	}
	for (const FGameplayAbilitySpecHandle& Handle : ToActivate)
		TryActivateAbility(Handle);
}


