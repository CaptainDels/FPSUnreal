#include "AbilitySystem/Executions/FPSDamageExecution.h"

#include "AbilitySystem/AttributeSets/FPSHealthSet.h"           // UFPSHealthSet: Armor (capture), IncomingDamage (output)
#include "AbilitySystemComponent.h"                             // UAbilitySystemComponent::GetAvatarActor, HasMatchingGameplayTag
#include "GameFramework/Actor.h"                                // AActor (avatars passed to the team test)
#include "GameplayEffect.h"                                     // FGameplayEffectSpec, FGameplayEffectCustomExecutionParameters/Output
#include "GameplayEffectAggregator.h"                           // FAggregatorEvaluateParameters
#include "GameplayEffectAttributeCaptureDefinition.h"           // FGameplayEffectAttributeCaptureDefinition
#include "GameplayEffectTypes.h"                                // EGameplayEffectAttributeCaptureSource, FGameplayModifierEvaluatedData, EGameplayModOp
#include "Helpers/FPSGameplayTags.h"                            // TAG_SetByCaller_Damage, TAG_Status_Invulnerable
#include "Helpers/FPSTeams.h"                                   // FPSTeams::AreAllies

namespace FPSDamageStatics
{
	/** Target's Armor, read at execution time (not snapshotted when the spec was made). */
	const FGameplayEffectAttributeCaptureDefinition& ArmorDef()
	{
		static const FGameplayEffectAttributeCaptureDefinition Definition(
			UFPSHealthSet::GetArmorAttribute(), EGameplayEffectAttributeCaptureSource::Target, /*bSnapshot=*/false);
		return Definition;
	}

	/** Armor value that halves damage. */
	constexpr float ArmorHalfDamage = 100.f;
}

UFPSDamageExecution::UFPSDamageExecution()
{
	RelevantAttributesToCapture.Add(FPSDamageStatics::ArmorDef());
}

void UFPSDamageExecution::Execute_Implementation(const FGameplayEffectCustomExecutionParameters& ExecutionParams,
	FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const
{
	const FGameplayEffectSpec& Spec = ExecutionParams.GetOwningSpec();

	// 1. Raw damage, chosen by whoever built the spec (weapon, ability, debug button…).
	const float RawDamage = FMath::Max(0.f, Spec.GetSetByCallerMagnitude(TAG_SetByCaller_Damage, /*WarnIfNotFound=*/true, /*DefaultIfNotFound=*/0.f));
	if (RawDamage <= 0.f)
		return;

	const UAbilitySystemComponent* SourceASC = ExecutionParams.GetSourceAbilitySystemComponent();
	const UAbilitySystemComponent* TargetASC = ExecutionParams.GetTargetAbilitySystemComponent();

	// 2. Invulnerable targets take no damage from anything (bullets, blasts, burn ticks, procs, detonations).
	if (TargetASC && TargetASC->HasMatchingGameplayTag(TAG_Status_Invulnerable))
		return;

	// 3. Friendly fire. Avatars, because a player's ASC lives on the PlayerState while its team is on the pawn.
	const AActor* SourceAvatar = SourceASC ? SourceASC->GetAvatarActor() : nullptr;
	const AActor* TargetAvatar = TargetASC ? TargetASC->GetAvatarActor() : nullptr;
	if (FPSTeams::AreAllies(SourceAvatar, TargetAvatar))
		return;

	// 4. Armor mitigation: Damage = Raw × 100 / (100 + Armor).
	FAggregatorEvaluateParameters EvaluateParameters;
	EvaluateParameters.SourceTags = Spec.CapturedSourceTags.GetAggregatedTags();
	EvaluateParameters.TargetTags = Spec.CapturedTargetTags.GetAggregatedTags();

	float Armor = 0.f;
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(FPSDamageStatics::ArmorDef(), EvaluateParameters, Armor);
	Armor = FMath::Max(Armor, 0.f);

	const float Damage = RawDamage * FPSDamageStatics::ArmorHalfDamage / (FPSDamageStatics::ArmorHalfDamage + Armor);

	// 5. Hand the result to the health set (shield first, then health, then death).
	OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(UFPSHealthSet::GetIncomingDamageAttribute(), EGameplayModOp::AddBase, Damage));
}
