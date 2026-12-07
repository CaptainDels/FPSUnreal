#include "AbilitySystem/Abilities/FPSGameplayAbility_Jump.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h" 
#include "GameFramework/Character.h"                       
#include "GameplayTagContainer.h"                          
#include "Helpers/FPSGameplayTags.h"

UFPSGameplayAbility_Jump::UFPSGameplayAbility_Jump()
{
	ActivationPolicy = EFPSAbilityActivationPolicy::WhileInputActive;
	FGameplayTagContainer AbilityAssetTags;
	AbilityAssetTags.AddTag(TAG_Ability_Locomotion_Jump);
	SetAssetTags(AbilityAssetTags);
	// Stunned is already blocked + cancelled by UFPSGameplayAbility.
	ActivationBlockedTags.AddTag(TAG_Status_Rooted);
	ActivationBlockedTags.AddTag(TAG_State_Airborne);   // no jumping in mid-air (a double-jump class will change this)
	CancelOnTagsAdded.AddTag(TAG_Status_Rooted);        // NOT Airborne: we become airborne by jumping!
}

bool UFPSGameplayAbility_Jump::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
	const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	const ACharacter* Character = ActorInfo ? Cast<ACharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	if (!Character || !Character->CanJump())
		return false;
	return Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

void UFPSGameplayAbility_Jump::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		return;
	}
	// End on landing: covers AI and players who keep the button held.
	UAbilityTask_WaitGameplayEvent* WaitLanded = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
		this, TAG_Event_Movement_Landed, /*OptionalExternalTarget=*/nullptr, /*OnlyTriggerOnce=*/true);
	WaitLanded->EventReceived.AddDynamic(this, &UFPSGameplayAbility_Jump::OnLanded);
	WaitLanded->ReadyForActivation();
	StartJump();
}

void UFPSGameplayAbility_Jump::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	if (IsEndAbilityValid(Handle, ActorInfo))
		StopJump();
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UFPSGameplayAbility_Jump::OnLanded(FGameplayEventData Payload)
{
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(),
		/*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
}

void UFPSGameplayAbility_Jump::StartJump()
{
	ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	if (Character && Character->IsLocallyControlled() && !Character->bPressedJump)
		Character->Jump();
}

void UFPSGameplayAbility_Jump::StopJump()
{
	ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	if (Character && Character->IsLocallyControlled() && Character->bPressedJump)
		Character->StopJumping();
}
