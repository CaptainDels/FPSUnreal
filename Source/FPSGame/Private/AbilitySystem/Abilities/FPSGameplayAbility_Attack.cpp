#include "AbilitySystem/Abilities/FPSGameplayAbility_Attack.h"

#include "Abilities/GameplayAbilityTypes.h"           // FGameplayAbilityActorInfo, FGameplayEventData
#include "AbilitySystem/Attack/FPSAttackHelpers.h"    // FPSAttack::ApplyPayloadsToHit
#include "AbilitySystem/Attack/FPSDelivery.h"         // UFPSDeliveryBase, FFPSProjectileSpawnContext
#include "AbilitySystemComponent.h"                   // target data RPCs
#include "Engine/HitResult.h"                         // FHitResult
#include "GameFramework/Actor.h"                      // AActor
#include "GameplayEffect.h"                           // FGameplayEffectSpec
#include "GameplayEffectTypes.h"                      // FGameplayEffectSpecHandle
#include "GameplayPrediction.h"                       // FScopedPredictionWindow, FPredictionKey
#include "GameplayTagContainer.h"                     // FGameplayTagContainer (asset tags)
#include "Helpers/FPSGameplayTags.h"                  // TAG_Ability_Action_Fire, TAG_Status_Silenced
#include "Interfaces/FPSCombatInterface.h"            // IFPSCombatInterface::GetAimRay

namespace FPSAttack
{
	/** Extra distance accepted on client-reported hits (movement between shot and validation). */
	constexpr float RangeTolerance = 200.f;

	/** How far from the shooter a projectile aim ray may start (eyes/muzzle + movement). */
	constexpr float AimOriginTolerance = 300.f;

	/** Length of the aim ray encoded in target data (only its direction matters). */
	constexpr float AimRayLength = 100.f;
}

UFPSGameplayAbility_Attack::UFPSGameplayAbility_Attack()
{
	ActivationPolicy = EFPSAbilityActivationPolicy::OnInputTriggered;

	FGameplayTagContainer AbilityAssetTags;
	AbilityAssetTags.AddTag(TAG_Ability_Action_Fire);
	SetAssetTags(AbilityAssetTags);

	ActivationBlockedTags.AddTag(TAG_Status_Silenced);   // Stunned and Dead come from the base
	ActivationBlockedTags.AddTag(TAG_State_Reloading_Locked);   // no shot until the magazine is in
	CancelAbilitiesWithTag.AddTag(TAG_Ability_Action_Reload);   // a shot after that ends the reload (State.Reloading goes away)
	CancelAbilitiesWithTag.AddTag(TAG_Ability_Locomotion_Sprint);   // a shot stops the sprint (predicted on the client, same on the server)


}

void UFPSGameplayAbility_Attack::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))   // fire-rate cooldown + ammo cost
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		return;
	}
	
	ApplySelfEffects(Handle, ActorInfo, ActivationInfo); 
	OnAttackCommitted(ActorInfo);
	UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();
	const FPredictionKey ActivationKey = ActivationInfo.GetActivationPredictionKey();

	TargetDataDelegateHandle = ASC->AbilityTargetDataSetDelegate(Handle, ActivationKey)
		.AddUObject(this, &UFPSGameplayAbility_Attack::OnTargetDataReady);

	if (IsLocallyControlled())
		PerformLocalTargeting();
	else
		ASC->CallReplicatedTargetDataDelegatesIfSet(Handle, ActivationKey);
}

void UFPSGameplayAbility_Attack::PerformLocalTargeting()
{
	const FFPSAttackSpec* Spec = GetAttackSpec();
	const IFPSCombatInterface* Combat = GetCombatInterfaceFromActorInfo();
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!Spec || !Spec->Delivery || !Combat || !Avatar || !ASC)
	{
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, true);
		return;
	}

	FScopedPredictionWindow ScopedPrediction(ASC, GetCurrentActivationInfo().GetActivationPredictionKey());

	FVector Origin, Direction;
	Combat->GetAimRay(Origin, Direction);

	FGameplayAbilityTargetDataHandle TargetData;
	if (Spec->Delivery->IsInstant())
	{
		TArray<FHitResult> Hits;
		Spec->Delivery->GatherHits(*Avatar, Origin, Direction, GetSpreadMultiplier(), Hits);
		for (const FHitResult& Hit : Hits)
			TargetData.Add(new FGameplayAbilityTargetData_SingleTargetHit(Hit));
	}
	else
	{
		// Projectile: send the exact aim ray; the server spawns from it.
		FHitResult AimRay;
		AimRay.TraceStart = Origin;
		AimRay.TraceEnd   = Origin + Direction * FPSAttack::AimRayLength;
		TargetData.Add(new FGameplayAbilityTargetData_SingleTargetHit(AimRay));
	}

	OnTargetDataReady(TargetData, FGameplayTag());
}

void UFPSGameplayAbility_Attack::OnTargetDataReady(const FGameplayAbilityTargetDataHandle& InData, FGameplayTag ApplicationTag)
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	const FGameplayAbilityActorInfo* ActorInfo = GetCurrentActorInfo();
	if (!ASC || !ActorInfo)
		return;

	FScopedPredictionWindow ScopedPrediction(ASC);
	const FGameplayAbilityTargetDataHandle TargetData = InData;

	// 1. Predicting client: send what it hit / where it aimed.
	if (ActorInfo->IsLocallyControlled() && !ActorInfo->IsNetAuthority())
	{
		ASC->CallServerSetReplicatedTargetData(GetCurrentAbilitySpecHandle(), GetCurrentActivationInfo().GetActivationPredictionKey(),
			TargetData, ApplicationTag, ASC->ScopedPredictionKey);
	}

	// 2. Server: validate, prepare payloads once, then deliver.
	const FFPSAttackSpec* Spec = GetAttackSpec();
	if (ActorInfo->IsNetAuthority() && Spec && Spec->Delivery)
	{
		const TArray<FFPSPreparedPayload> Prepared = PreparePayloads(*Spec);

		if (Spec->Delivery->IsInstant())
		{
			const int32 MaxHits = FMath::Min(TargetData.Num(), Spec->Delivery->GetMaxHitsPerShot());
			for (int32 Index = 0; Index < MaxHits; ++Index)
			{
				const FGameplayAbilityTargetData* Data = TargetData.Get(Index);
				const FHitResult* Hit = Data ? Data->GetHitResult() : nullptr;
				if (Hit && IsHitAcceptable(*Hit, *Spec->Delivery))
					FPSAttack::ApplyPayloadsToHit(*ASC, Prepared, *Hit);
			}
		}
		else if (TargetData.Num() > 0)
		{
			const FGameplayAbilityTargetData* Data = TargetData.Get(0);
			const FHitResult* AimRay = Data ? Data->GetHitResult() : nullptr;
			if (AimRay && IsAimAcceptable(*AimRay))
			{
				FFPSProjectileSpawnContext Context;
				Context.Shooter   = GetAvatarActorFromActorInfo();
				Context.SourceASC = ASC;
				Context.Origin    = AimRay->TraceStart;
				Context.Direction = (AimRay->TraceEnd - AimRay->TraceStart).GetSafeNormal();
				Context.Payloads  = Prepared;
				Context.SpeedMultiplier           = GetProjectileSpeedMultiplier();
				Context.ExplosionRadiusMultiplier = GetExplosionRadiusMultiplier();
				Context.SpreadMultiplier          = GetSpreadMultiplier();
				Spec->Delivery->SpawnProjectiles(Context);
			}
		}
	}

	ASC->ConsumeClientReplicatedTargetData(GetCurrentAbilitySpecHandle(), GetCurrentActivationInfo().GetActivationPredictionKey());
	EndAbility(GetCurrentAbilitySpecHandle(), ActorInfo, GetCurrentActivationInfo(), /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
}

bool UFPSGameplayAbility_Attack::IsHitAcceptable(const FHitResult& Hit, const UFPSDeliveryBase& Delivery) const
{
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!Avatar || !Hit.GetActor())
		return false;   // world geometry: no payload (impact effects come later)

	const float MaxDistance = Delivery.GetMaxRange() + FPSAttack::RangeTolerance;
	return FVector::DistSquared(Avatar->GetActorLocation(), Hit.ImpactPoint) <= FMath::Square(MaxDistance);
}

bool UFPSGameplayAbility_Attack::IsAimAcceptable(const FHitResult& AimData) const
{
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!Avatar)
		return false;

	const bool bHasDirection = !(AimData.TraceEnd - AimData.TraceStart).IsNearlyZero();
	const bool bStartsNearShooter = FVector::DistSquared(Avatar->GetActorLocation(), AimData.TraceStart) <= FMath::Square(FPSAttack::AimOriginTolerance);
	return bHasDirection && bStartsNearShooter;
}

TArray<FFPSPreparedPayload> UFPSGameplayAbility_Attack::PreparePayloads(const FFPSAttackSpec& Spec) const
{
	TArray<FFPSPreparedPayload> Prepared;
	const int32 Level = GetAbilityLevel();

	for (const FFPSHitPayload& Payload : Spec.Payloads)
	{
		if (!Payload.Effect)
			continue;

		FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(Payload.Effect, Level);
		FGameplayEffectSpec* EffectSpec = SpecHandle.Data.Get();
		if (!EffectSpec)
			continue;

		if (Payload.SetByCallerTag.IsValid())
		{
			EffectSpec->SetSetByCallerMagnitude(Payload.SetByCallerTag,
				Payload.Magnitude.GetValueAtLevel(Level) * GetPayloadMagnitudeMultiplier(Payload));
		}

		FFPSPreparedPayload& Entry = Prepared.AddDefaulted_GetRef();
		Entry.Spec   = SpecHandle;
		Entry.Chance = Payload.Chance;
		Entry.Targets = Payload.Targets;
	}
	return Prepared;
}

void UFPSGameplayAbility_Attack::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (IsEndAbilityValid(Handle, ActorInfo))
	{
		if (UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr)
		{
			const FPredictionKey ActivationKey = ActivationInfo.GetActivationPredictionKey();
			ASC->AbilityTargetDataSetDelegate(Handle, ActivationKey).Remove(TargetDataDelegateHandle);
			ASC->ConsumeClientReplicatedTargetData(Handle, ActivationKey);
		}
		TargetDataDelegateHandle.Reset();
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UFPSGameplayAbility_Attack::ApplySelfEffects(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo) const
{
	const FFPSAttackSpec* Spec = GetAttackSpec();
	if (!Spec)
		return;

	const int32 Level = GetAbilityLevel(Handle, ActorInfo);
	for (const TSubclassOf<UGameplayEffect>& EffectClass : Spec->SelfEffects)
	{
		if (EffectClass)
			ApplyGameplayEffectToOwner(Handle, ActorInfo, ActivationInfo, EffectClass->GetDefaultObject<UGameplayEffect>(), Level);
	}
}

