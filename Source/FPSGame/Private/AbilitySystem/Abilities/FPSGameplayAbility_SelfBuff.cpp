#include "AbilitySystem/Abilities/FPSGameplayAbility_SelfBuff.h"

#include "Abilities/GameplayAbilityTypes.h"          // FGameplayAbilityActorInfo
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"   // UAbilityTask_WaitDelay
#include "AbilitySystemComponent.h"                  // ApplyModToAttribute, RemoveActiveGameplayEffect, GetNumericAttribute
#include "GameplayEffect.h"                          // UGameplayEffect, FGameplayEffectSpec, FGameplayModifierInfo
#include "GameplayEffectTypes.h"                     // EGameplayModOp, EGameplayEffectDurationType, FGameplayEffectSpecHandle
#include "Helpers/FPSGameplayTags.h"                 // TAG_Status_Silenced, TAG_Status_Stunned

UFPSGameplayAbility_SelfBuff::UFPSGameplayAbility_SelfBuff()
{
	ActivationPolicy = EFPSAbilityActivationPolicy::OnInputTriggered;
	ActivationBlockedTags.AddTag(TAG_Status_Silenced);

	// Stun still prevents CASTING (ActivationBlockedTags from the base), but must not strip a buff already running.
	CancelOnTagsAdded.RemoveTag(TAG_Status_Stunned);
}

void UFPSGameplayAbility_SelfBuff::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// Deferred cooldown: pay the cost now, the cooldown is applied in EndAbility.
	// (CanActivateAbility already checked the cooldown.)
	const bool bCommitted = bCooldownStartsOnBuffEnd
		? CommitAbilityCost(Handle, ActorInfo, ActivationInfo)
		: CommitAbility(Handle, ActorInfo, ActivationInfo);
	if (!bCommitted)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		return;
	}
	bBuffCommitted = true;
	const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	const bool bAuthority = ASC && ASC->IsOwnerActorAuthoritative();
	const int32 Level = GetAbilityLevel(Handle, ActorInfo);
	// … rest unchanged

	BuffEffectHandles.Reset();
	InstantGrants.Reset();

	for (const TSubclassOf<UGameplayEffect>& EffectClass : BuffEffects)
	{
		if (!EffectClass)
			continue;

		const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(Handle, ActorInfo, ActivationInfo, EffectClass, Level);
		FGameplayEffectSpec* Spec = SpecHandle.Data.Get();
		if (!Spec || !Spec->Def)
			continue;

		const bool bInstant = Spec->Def->DurationPolicy == EGameplayEffectDurationType::Instant;
		if (bInstant && bAuthority)
			RecordInstantGrants(*Spec);   // before applying: what this activation is about to give

		// Predicted on the owning client, like the cooldown (Instant ones are temporarily predicted, then confirmed).
		const FActiveGameplayEffectHandle AppliedHandle = ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, SpecHandle);
		if (!bInstant)
			BuffEffectHandles.Add(AppliedHandle);
	}

	UAbilityTask_WaitDelay* WaitTask = UAbilityTask_WaitDelay::WaitDelay(this, BuffDuration);
	WaitTask->OnFinish.AddDynamic(this, &UFPSGameplayAbility_SelfBuff::OnBuffFinished);
	WaitTask->ReadyForActivation();
}

void UFPSGameplayAbility_SelfBuff::RecordInstantGrants(FGameplayEffectSpec& Spec)
{
	Spec.CalculateModifierMagnitudes();   // evaluates scalable floats / SetByCaller at this level

	const TArray<FGameplayModifierInfo>& Modifiers = Spec.Def->Modifiers;
	for (int32 ModifierIndex = 0; ModifierIndex < Modifiers.Num(); ++ModifierIndex)
	{
		const FGameplayModifierInfo& Modifier = Modifiers[ModifierIndex];
		if (Modifier.ModifierOp != EGameplayModOp::AddBase || !Modifier.Attribute.IsValid())
			continue;   // only additive grants can be "taken back"

		const float Amount = Spec.GetModifierMagnitude(ModifierIndex);   // stack factoring follows the effect's own setting
		if (Amount > 0.f)
			InstantGrants.Emplace(Modifier.Attribute, Amount);
	}
}

void UFPSGameplayAbility_SelfBuff::OnBuffFinished()
{
	const UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!ASC || !ASC->IsOwnerActorAuthoritative())
		return;   // client waits for the server's end (the server owns the grant removal)

	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
}

void UFPSGameplayAbility_SelfBuff::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (IsEndAbilityValid(Handle, ActorInfo))
	{
		if (UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr)
		{
			// 1. Stat bonuses: gone (server; the client's copies follow by replication).
			for (FActiveGameplayEffectHandle& EffectHandle : BuffEffectHandles)
				RemoveEffectFromOwner(ActorInfo, EffectHandle);

			// 2. Pools: take back what is LEFT of what we granted (damage may have eaten part of it).
			if (ASC->IsOwnerActorAuthoritative())
			{
				for (const TPair<FGameplayAttribute, float>& Grant : InstantGrants)
				{
					const float Left = FMath::Min(Grant.Value, ASC->GetNumericAttribute(Grant.Key));
					if (Left > 0.f)
						ASC->ApplyModToAttribute(Grant.Key, EGameplayModOp::AddBase, -Left);
				}
			}
		}
		BuffEffectHandles.Reset();
		InstantGrants.Reset();
		// 3. Deferred cooldown: starts now. Server only in practice: on the client there is no prediction
		//    window any more at this point, so the apply is skipped and the server's cooldown replicates.
		if (bCooldownStartsOnBuffEnd && bBuffCommitted)
			CommitAbilityCooldown(Handle, ActorInfo, ActivationInfo, /*ForceCooldown=*/true);
		bBuffCommitted = false;
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
