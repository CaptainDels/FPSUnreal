#include "AbilitySystem/Abilities/FPSGameplayAbility_Sprint.h"

#include "Abilities/GameplayAbilityTypes.h"            // FGameplayAbilityActorInfo (AvatarActor)
#include "Component/FPSCharacterMovementComponent.h"   // UFPSCharacterMovementComponent::SetWantsToSprint
#include "GameFramework/Character.h"                   // ACharacter::GetCharacterMovement
#include "GameplayTagContainer.h"                      // FGameplayTagContainer (asset tags)
#include "Helpers/FPSGameplayTags.h"                   // TAG_Ability_Locomotion_Sprint, TAG_State_Sprinting, TAG_Status_Rooted, TAG_State_Aiming

UFPSGameplayAbility_Sprint::UFPSGameplayAbility_Sprint()
{
	ActivationPolicy = EFPSAbilityActivationPolicy::WhileInputActive;

	FGameplayTagContainer AbilityAssetTags;
	AbilityAssetTags.AddTag(TAG_Ability_Locomotion_Sprint);
	SetAssetTags(AbilityAssetTags);

	ActivationOwnedTags.AddTag(TAG_State_Sprinting);
	// No sprint between two shots: the fire cooldown (1 / FireRate) is present for the whole burst.
	// Blocking only (not cancelling): the shot itself already cancels the sprint (Attack's CancelAbilitiesWithTag).
	ActivationBlockedTags.AddTag(TAG_Cooldown_Attack_Primary);

	// CancelOnTagsAdded also blocks activation (UFPSGameplayAbility::CanActivateAbility). Stunned comes from the base.
	CancelOnTagsAdded.AddTag(TAG_Status_Rooted);
	CancelOnTagsAdded.AddTag(TAG_State_Aiming);
}

UFPSCharacterMovementComponent* UFPSGameplayAbility_Sprint::GetFPSMovement(const FGameplayAbilityActorInfo* ActorInfo)
{
	const ACharacter* Character = ActorInfo ? Cast<ACharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	return Character ? Cast<UFPSCharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr;
}

bool UFPSGameplayAbility_Sprint::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!GetFPSMovement(ActorInfo))
		return false;   // no movement component that understands sprint

	return Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

void UFPSGameplayAbility_Sprint::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		return;
	}

	SetSprinting(true);
}

void UFPSGameplayAbility_Sprint::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (IsEndAbilityValid(Handle, ActorInfo))
		SetSprinting(false);

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UFPSGameplayAbility_Sprint::SetSprinting(bool bSprinting) const
{
	// Intent is owned by the controlling machine; the server learns it from saved moves.
	if (!IsLocallyControlled())
		return;

	if (UFPSCharacterMovementComponent* Movement = GetFPSMovement(GetCurrentActorInfo()))
		Movement->SetWantsToSprint(bSprinting);
}
