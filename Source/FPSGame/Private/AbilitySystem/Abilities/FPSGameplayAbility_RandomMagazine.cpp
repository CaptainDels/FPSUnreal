#include "AbilitySystem/Abilities/FPSGameplayAbility_RandomMagazine.h"

#include "Abilities/GameplayAbilityTriggerType.h"   // FAbilityTriggerData, EGameplayAbilityTriggerSource
#include "Abilities/GameplayAbilityTypes.h"         // FGameplayAbilityActorInfo
#include "Component/FPSLoadoutComponent.h"          // UFPSLoadoutComponent::SetMagazineModifier
#include "Data/FPSWeaponModifierDefinition.h"       // UFPSWeaponModifierDefinition
#include "GameFramework/Actor.h"                    // AActor::FindComponentByClass
#include "Helpers/FPSGameplayTags.h"                // TAG_Event_Weapon_Reload, TAG_Status_Stunned

UFPSGameplayAbility_RandomMagazine::UFPSGameplayAbility_RandomMagazine()
{
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;   // the reload event is server-side

	// Triggered by the reload event: no input, no Blueprint trigger setup needed.
	FAbilityTriggerData ReloadTrigger;
	ReloadTrigger.TriggerTag = TAG_Event_Weapon_Reload;
	ReloadTrigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(ReloadTrigger);

	// Reloading while stunned is impossible anyway; never let a stun skip a roll.
	ActivationBlockedTags.RemoveTag(TAG_Status_Stunned);
	CancelOnTagsAdded.RemoveTag(TAG_Status_Stunned);
}

void UFPSGameplayAbility_RandomMagazine::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// The loadout lives on the ASC's owner (the PlayerState for players). No class cast: any owner with a loadout works.
	AActor* OwnerActor = GetOwningActorFromActorInfo();
	UFPSLoadoutComponent* Loadout = OwnerActor ? OwnerActor->FindComponentByClass<UFPSLoadoutComponent>() : nullptr;

	if (Loadout && ShellPool.Num() > 0 && CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		TArray<const UFPSWeaponModifierDefinition*> Candidates;
		for (const TObjectPtr<const UFPSWeaponModifierDefinition>& Shell : ShellPool)
		{
			if (Shell && !(bNeverRepeat && ShellPool.Num() > 1 && Shell == Loadout->GetIncomingRoundType()))
				Candidates.Add(Shell);
		}

		// Every round loaded by THIS reload gets this type; rounds already in the magazine keep theirs.
		if (Candidates.Num() > 0)
			Loadout->SetIncomingRoundType(Candidates[FMath::RandRange(0, Candidates.Num() - 1)]);
	}

	EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/false, /*bWasCancelled=*/false);
}

