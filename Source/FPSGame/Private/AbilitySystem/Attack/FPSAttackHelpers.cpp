#include "AbilitySystem/Attack/FPSAttackHelpers.h"

#include "AbilitySystem/Attack/FPSAttackTypes.h"   // FFPSPreparedPayload, EFPSPayloadTargets
#include "GameFramework/Character.h"                    // ACharacter
#include "GameFramework/CharacterMovementComponent.h"
#include "Abilities/GameplayAbilityTypes.h"        // FGameplayEventData
#include "AbilitySystemComponent.h"                // ApplyGameplayEffectSpecToTarget, HandleGameplayEvent, GetAvatarActor
#include "AbilitySystemGlobals.h"                  // UAbilitySystemGlobals::GetAbilitySystemComponentFromActor
#include "Engine/HitResult.h"                      // FHitResult
#include "GameFramework/Actor.h"                   // AActor
#include "GameplayEffect.h"                        // FGameplayEffectSpec (copy, SetContext)
#include "GameplayEffectTypes.h"                   // FGameplayEffectContextHandle
#include "Helpers/FPSGameplayTags.h"               // TAG_Event_Hit
#include "Helpers/FPSTeams.h"                      // FPSTeams::AreAllies

namespace
{
	bool PassesTargetFilter(EFPSPayloadTargets Filter, const AActor* Source, const AActor* Target)
	{
		switch (Filter)
		{
		case EFPSPayloadTargets::Any:    return true;
		case EFPSPayloadTargets::Allies: return Source == Target || FPSTeams::AreAllies(Source, Target);
		default:                         return !FPSTeams::AreAllies(Source, Target);
		}
	}
}

void FPSAttack::ApplyPayloadsToHit(UAbilitySystemComponent& SourceASC, const TArray<FFPSPreparedPayload>& Payloads, const FHitResult& Hit)
{
	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Hit.GetActor());
	if (!TargetASC)
		return;   // a wall, a crate: nothing to apply

	// Avatars, like the damage execution: a player's ASC lives on the PlayerState, its team on the pawn.
	const AActor* SourceAvatar = SourceASC.GetAvatarActor();
	const AActor* TargetAvatar = TargetASC->GetAvatarActor();

	for (const FFPSPreparedPayload& Payload : Payloads)
	{
		const FGameplayEffectSpec* PreparedSpec = Payload.Spec.Data.Get();
		if (!PreparedSpec || !PassesTargetFilter(Payload.Targets, SourceAvatar, TargetAvatar))
			continue;
		if (Payload.Chance < 1.f && FMath::FRand() > Payload.Chance)
			continue;   // rolled per target

		// Own copy + own context per target: the prepared spec is shared by every target of this shot.
		FGameplayEffectSpec TargetSpec(*PreparedSpec);
		FGameplayEffectContextHandle Context = TargetSpec.GetContext().Duplicate();
		Context.AddHitResult(Hit, /*bReset=*/true);
		TargetSpec.SetContext(Context);

		SourceASC.ApplyGameplayEffectSpecToTarget(TargetSpec, TargetASC);
	}

	// "On hit" means hitting an enemy: shooting a teammate must not proc your items.
	if (!PassesTargetFilter(EFPSPayloadTargets::Enemies, SourceAvatar, TargetAvatar))
		return;

	FGameplayEventData HitEvent;
	HitEvent.EventTag   = TAG_Event_Hit;
	HitEvent.Instigator = SourceASC.GetAvatarActor();
	HitEvent.Target     = Hit.GetActor();
	SourceASC.HandleGameplayEvent(TAG_Event_Hit, &HitEvent);
}

void FPSAttack::ApplyKnockback(AActor* Target, const FVector& VelocityChange)
{
	const ACharacter* Character = Cast<ACharacter>(Target);
	UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Movement || VelocityChange.IsNearlyZero())
		return;

	Movement->AddImpulse(VelocityChange, /*bVelocityChange=*/true);
}

