#include "AbilitySystem/Abilities/FPSGameplayAbility_Proc.h"

#include "AbilitySystemComponent.h"      // ApplyGameplayEffectSpecToTarget
#include "AbilitySystemGlobals.h"        // UAbilitySystemGlobals::GetAbilitySystemComponentFromActor
#include "GameFramework/Actor.h"         // AActor
#include "GameplayEffect.h"              // FGameplayEffectSpec
#include "GameplayEffectTypes.h"         // FGameplayEffectSpecHandle
#include "Helpers/FPSGameplayTags.h"     // TAG_Status_Stunned

UFPSGameplayAbility_Proc::UFPSGameplayAbility_Proc()
{
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;   // events are server-side

	// Items keep working while stunned (on-hit burn from a DoT, heal on kill…). Dead still blocks (base class).
	ActivationBlockedTags.RemoveTag(TAG_Status_Stunned);
	CancelOnTagsAdded.RemoveTag(TAG_Status_Stunned);
}

void UFPSGameplayAbility_Proc::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	const bool bRolled = TriggerEventData && (ProcChance >= 1.f || FMath::FRand() < ProcChance);
	if (!bRolled || !CommitAbility(Handle, ActorInfo, ActivationInfo))   // optional internal cooldown via CooldownDuration
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/false, /*bWasCancelled=*/true);
		return;
	}

	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	UAbilitySystemComponent* TargetASC = ResolveTargetASC(*TriggerEventData);
	if (ProcEffect && SourceASC && TargetASC)
	{
		const int32 Level = GetAbilityLevel();   // = stacks of the item that granted this ability
		const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(ProcEffect, Level);
		if (FGameplayEffectSpec* Spec = SpecHandle.Data.Get())
		{
			if (SetByCallerTag.IsValid())
				Spec->SetSetByCallerMagnitude(SetByCallerTag, MagnitudePerStack * Level);
			SourceASC->ApplyGameplayEffectSpecToTarget(*Spec, TargetASC);   // direct: never re-sends Event.Hit
		}
	}

	K2_OnProc(*TriggerEventData);
	EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/false, /*bWasCancelled=*/false);
}

UAbilitySystemComponent* UFPSGameplayAbility_Proc::ResolveTargetASC(const FGameplayEventData& EventData) const
{
	if (EffectTarget == EFPSProcTarget::Self)
		return GetAbilitySystemComponentFromActorInfo();
	return UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(EventData.Target.Get());
}
