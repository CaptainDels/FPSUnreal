#include "AbilitySystem/Abilities/FPSGameplayAbility_Rebolt.h"
#include "Interfaces/FPSCombatInterface.h" 
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"      // UAbilityTask_WaitDelay
#include "AbilitySystem/AttributeSets/FPSWeaponSet.h"   // UFPSWeaponSet::GetFireRateAttribute
#include "AbilitySystemComponent.h"                     // GetGameplayAttributeValue
#include "GameplayTagContainer.h"                       // FGameplayTagContainer (asset tags)
#include "Helpers/FPSGameplayTags.h"                    // tags

UFPSGameplayAbility_Rebolt::UFPSGameplayAbility_Rebolt()
{
	ActivationPolicy = EFPSAbilityActivationPolicy::OnInputTriggered;   // never bound to input: Fire/Reload start it

	FGameplayTagContainer AbilityAssetTags;
	AbilityAssetTags.AddTag(TAG_Ability_Action_Rebolt);
	SetAssetTags(AbilityAssetTags);

	ActivationOwnedTags.AddTag(TAG_State_Rebolting);
	BlockAbilitiesWithTag.AddTag(TAG_Ability_Action_Fire);   // no shot until the bolt is closed

	// Hands keep working through a stun: an interrupted rebolt would leave a shot available without cycling.
	ActivationBlockedTags.RemoveTag(TAG_Status_Stunned);
	CancelOnTagsAdded.RemoveTag(TAG_Status_Stunned);
}

float UFPSGameplayAbility_Rebolt::GetReboltDuration() const
{
	const UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	bool bFound = false;
	const float FireRate = ASC ? ASC->GetGameplayAttributeValue(UFPSWeaponSet::GetFireRateAttribute(), bFound) : 0.f;
	return (bFound && FireRate > 0.f) ? 1.f / FireRate : FallbackDuration;
}

void UFPSGameplayAbility_Rebolt::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		return;
	}

	// One duration for everything: this timer AND the animation (the avatar receives it, so the two can't drift).
	const float Duration = GetReboltDuration();
	if (IFPSCombatInterface* Combat = Cast<IFPSCombatInterface>(GetAvatarActorFromActorInfo()))
		Combat->OnRechamberStarted(Duration);

	UAbilityTask_WaitDelay* WaitTask = UAbilityTask_WaitDelay::WaitDelay(this, Duration);
	WaitTask->OnFinish.AddDynamic(this, &UFPSGameplayAbility_Rebolt::OnReboltFinished);
	WaitTask->ReadyForActivation();
}


void UFPSGameplayAbility_Rebolt::OnReboltFinished()
{
	// Both machines may end: nothing here is server-only. If the client's end reaches the server first,
	// the server just allows the next shot a few ms earlier (lenient, never a refused shot).
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
}
