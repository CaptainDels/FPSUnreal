#include "AbilitySystem/Abilities/FPSGameplayAbility_Dash.h"

#include "Abilities/GameplayAbilityTypes.h"                          // FGameplayAbilityActorInfo (AvatarActor)
#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"   // UAbilityTask_ApplyRootMotionConstantForce
#include "GameFramework/Character.h"                                 // ACharacter
#include "GameFramework/CharacterMovementComponent.h"                // UCharacterMovementComponent::IsFalling
#include "GameFramework/RootMotionSource.h"                          // ERootMotionFinishVelocityMode
#include "GameplayTagContainer.h"                                    // FGameplayTagContainer (asset tags)
#include "Helpers/FPSGameplayTags.h"                                 // TAG_Ability_Locomotion_Movement, TAG_State_Dashing, TAG_Status_Rooted, TAG_Cooldown_Movement_Dash

namespace FPSDash
{
	/** Below this ground speed we dash where we face instead of where we move. */
	constexpr float MinSpeedForVelocityDirection = 50.f;
}

UFPSGameplayAbility_Dash::UFPSGameplayAbility_Dash()
{
	ActivationPolicy = EFPSAbilityActivationPolicy::OnInputTriggered;

	FGameplayTagContainer AbilityAssetTags;
	AbilityAssetTags.AddTag(TAG_Ability_Locomotion_Movement);
	SetAssetTags(AbilityAssetTags);

	ActivationOwnedTags.AddTag(TAG_State_Dashing);
	CancelOnTagsAdded.AddTag(TAG_Status_Rooted);   // also blocks activation; Stunned comes from the base

	CooldownDuration = FScalableFloat(3.f);
	CooldownTags.AddTag(TAG_Cooldown_Movement_Dash);
}

bool UFPSGameplayAbility_Dash::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	const ACharacter* Character = ActorInfo ? Cast<ACharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	if (!Character || !Character->GetCharacterMovement())
		return false;

	if (!bAllowInAir && Character->GetCharacterMovement()->IsFalling())
		return false;

	return Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

void UFPSGameplayAbility_Dash::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))   // checks + applies the cooldown
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		return;
	}

	const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	if (!Character)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		return;
	}

	UAbilityTask_ApplyRootMotionConstantForce* DashTask = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
		this,
		TEXT("Dash"),
		ComputeDashDirection(*Character),
		/*Strength=*/DashDistance / DashDuration,          // cm/s needed to cover the distance in the duration
		/*Duration=*/DashDuration,
		/*bIsAdditive=*/false,                             // override velocity: input can't steer the dash
		/*StrengthOverTime=*/nullptr,
		ERootMotionFinishVelocityMode::ClampVelocity,
		/*SetVelocityOnFinish=*/FVector::ZeroVector,
		/*ClampVelocityOnFinish=*/ExitSpeed,
		/*bEnableGravity=*/bApplyGravity);

	DashTask->OnFinish.AddDynamic(this, &UFPSGameplayAbility_Dash::OnDashFinished);
	DashTask->ReadyForActivation();
}

void UFPSGameplayAbility_Dash::OnDashFinished()
{
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(),
		/*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
}

FVector UFPSGameplayAbility_Dash::ComputeDashDirection(const ACharacter& Character) const
{
	const FVector Velocity = Character.GetVelocity();
	if (Velocity.SizeSquared2D() >= FMath::Square(FPSDash::MinSpeedForVelocityDirection))
		return Velocity.GetSafeNormal2D();

	return Character.GetActorForwardVector().GetSafeNormal2D();
}
