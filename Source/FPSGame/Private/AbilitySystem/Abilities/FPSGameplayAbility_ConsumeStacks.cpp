#include "AbilitySystem/Abilities/FPSGameplayAbility_ConsumeStacks.h"

#include "Abilities/GameplayAbilityTypes.h"           // FGameplayAbilityActorInfo
#include "AbilitySystem/FPSAbilitySystemRegistry.h"   // UFPSAbilitySystemRegistry::GetAll
#include "AbilitySystemComponent.h"                   // GetActiveEffects, GetCurrentStackCount, RemoveActiveGameplayEffect
#include "ActiveGameplayEffectHandle.h"               // FActiveGameplayEffectHandle
#include "Component/FPSAbilitySystemComponent.h"      // UFPSAbilitySystemComponent
#include "Engine/World.h"                             // UWorld::GetSubsystem
#include "GameplayEffect.h"                           // FGameplayEffectQuery, FActiveGameplayEffect, FGameplayEffectSpec
#include "GameplayEffectTypes.h"                      // FGameplayEffectSpecHandle, FGameplayEffectContextHandle

UFPSGameplayAbility_ConsumeStacks::UFPSGameplayAbility_ConsumeStacks()
{
	ActivationPolicy = EFPSAbilityActivationPolicy::OnInputTriggered;
	ActivationBlockedTags.AddTag(TAG_Status_Silenced);   // a skill, not a weapon: silence stops it
}

void UFPSGameplayAbility_ConsumeStacks::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))   // cooldown (predicted)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		return;
	}

	// Stacks live on the server's copies of the targets' effects (enemies replicate Minimal: clients don't have them).
	if (ActorInfo && ActorInfo->IsNetAuthority())
		ConsumeStacksOnServer();

	EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
}

int32 UFPSGameplayAbility_ConsumeStacks::ConsumeStacksOnServer()
{
	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	UWorld* World = GetWorld();
	UFPSAbilitySystemRegistry* Registry = World ? World->GetSubsystem<UFPSAbilitySystemRegistry>() : nullptr;
	if (!SourceASC || !Registry)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: no source ASC or no registry."), *GetName());
		return 0;
	}
	if (!StackEffect || !PerStackEffect)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: Stack Effect or Per Stack Effect is not set (granted the C++ class instead of the Blueprint?)."), *GetName());
		return 0;
	}

	// Only stacks WE applied (GE_Stake aggregates by source: each Curser owns their own stack).
	FGameplayEffectQuery OurStacksQuery(FActiveGameplayEffectQueryCustomMatch::CreateLambda(
		[SourceASC](const FActiveGameplayEffect& Effect)
		{
			return Effect.Spec.GetContext().GetInstigatorAbilitySystemComponent() == SourceASC;
		}));
	OurStacksQuery.EffectDefinition = StackEffect;

	const int32 Level = GetAbilityLevel();
	const float PerStack = MagnitudePerStack.GetValueAtLevel(Level);

	TArray<UFPSAbilitySystemComponent*> Candidates;
	Registry->GetAll(Candidates);

	int32 TaggedTargets = 0;
	int32 TargetsAffected = 0;
	for (UFPSAbilitySystemComponent* TargetASC : Candidates)
	{
		if (!TargetASC || (RequiredTargetTag.IsValid() && !TargetASC->HasMatchingGameplayTag(RequiredTargetTag)))
			continue;   // cheap skip: no stakes from anyone
		++TaggedTargets;

		const TArray<FActiveGameplayEffectHandle> StackHandles = TargetASC->GetActiveEffects(OurStacksQuery);
		int32 Stacks = 0;
		for (const FActiveGameplayEffectHandle& StackHandle : StackHandles)
			Stacks += TargetASC->GetCurrentStackCount(StackHandle);

		UE_LOG(LogTemp, Log, TEXT("%s: %s has %s, %d effect(s) from us, %d stack(s)."), *GetName(),
			*GetNameSafe(TargetASC->GetAvatarActor()), *RequiredTargetTag.ToString(), StackHandles.Num(), Stacks);
		if (Stacks <= 0)
			continue;   // staked, but not by us (or by another effect class)

		if (bRemoveStacks)
		{
			for (const FActiveGameplayEffectHandle& StackHandle : StackHandles)
				TargetASC->RemoveActiveGameplayEffect(StackHandle);   // all stacks
		}

		const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(PerStackEffect, Level);
		if (FGameplayEffectSpec* Spec = SpecHandle.Data.Get())
		{
			if (SetByCallerTag.IsValid())
				Spec->SetSetByCallerMagnitude(SetByCallerTag, PerStack * Stacks);
			SourceASC->ApplyGameplayEffectSpecToTarget(*Spec, TargetASC);
			++TargetsAffected;
		}
	}

	UE_LOG(LogTemp, Log, TEXT("%s: %d registered ASC(s), %d with %s, %d detonated."), *GetName(),
		Candidates.Num(), TaggedTargets, *RequiredTargetTag.ToString(), TargetsAffected);
	return TargetsAffected;
}

