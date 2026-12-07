#include "AbilitySystem/Abilities/FPSGameplayAbility_Aim.h"

#include "Abilities/GameplayAbilityTypes.h"   // FGameplayAbilityActorInfo (AbilitySystemComponent)
#include "AbilitySystemComponent.h"           // UAbilitySystemComponent::RemoveActiveGameplayEffect
#include "GameplayEffect.h"                   // UGameplayEffect (TSubclassOf → spec)
#include "GameplayEffectTypes.h"              // FGameplayEffectSpecHandle
#include "GameplayTagContainer.h"             // FGameplayTagContainer (asset tags)
#include "Helpers/FPSGameplayTags.h"          // TAG_Ability_Action_Aim, TAG_State_Aiming, TAG_Status_Silenced

UFPSGameplayAbility_Aim::UFPSGameplayAbility_Aim()
{
	ActivationPolicy = EFPSAbilityActivationPolicy::WhileInputActive;

	FGameplayTagContainer AbilityAssetTags;
	AbilityAssetTags.AddTag(TAG_Ability_Action_Aim);
	SetAssetTags(AbilityAssetTags);

	ActivationOwnedTags.AddTag(TAG_State_Aiming);   // Sprint cancels itself on this tag

	CancelOnTagsAdded.AddTag(TAG_Status_Silenced);  // weapon actions; Stunned comes from the base. Rooted does NOT stop aiming.
}

void UFPSGameplayAbility_Aim::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		return;
	}

	if (AimingEffect)
	{
		const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(Handle, ActorInfo, ActivationInfo,
			AimingEffect, GetAbilityLevel(Handle, ActorInfo));
		AimingEffectHandle = ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, SpecHandle);
	}
}

void UFPSGameplayAbility_Aim::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (IsEndAbilityValid(Handle, ActorInfo))
		RemoveEffectFromOwner(ActorInfo, AimingEffectHandle);   // server removes; clients rely on State.Aiming (ongoing requirement)

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

