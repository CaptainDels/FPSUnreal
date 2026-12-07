#include "AbilitySystem/Abilities/FPSGameplayAbility_Charge.h"

#include "Abilities/GameplayAbilityTypes.h"                             // FGameplayAbilityActorInfo
#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"   // UAbilityTask_ApplyRootMotionConstantForce
#include "AbilitySystem/Attack/FPSAttackHelpers.h"                      // FPSAttack::ApplyKnockback
#include "AbilitySystemComponent.h"                                     // ApplyGameplayEffectSpecToTarget
#include "AbilitySystemGlobals.h"                                       // UAbilitySystemGlobals::GetAbilitySystemComponentFromActor
#include "CollisionQueryParams.h"                                       // FCollisionQueryParams, FCollisionObjectQueryParams, SCENE_QUERY_STAT
#include "CollisionShape.h"                                             // FCollisionShape
#include "Components/CapsuleComponent.h"                                // UCapsuleComponent
#include "Engine/HitResult.h"                                           // FHitResult
#include "Engine/World.h"                                               // UWorld::SweepMultiByObjectType
#include "GameFramework/Character.h"                                    // ACharacter
#include "GameFramework/CharacterMovementComponent.h"                   // IsFalling
#include "GameFramework/RootMotionSource.h"                             // ERootMotionFinishVelocityMode
#include "GameplayEffect.h"                                             // FGameplayEffectSpec
#include "GameplayEffectTypes.h"                                        // FGameplayEffectSpecHandle
#include "GameplayTagContainer.h"                                       // FGameplayTagContainer (asset tags)
#include "Helpers/FPSGameplayTags.h"                                    // tags
#include "Helpers/FPSTeams.h"                                           // FPSTeams::AreAllies
#include "TimerManager.h"                                               // FTimerManager

namespace FPSCharge
{
	/** Seconds between hit sweeps. Each sweep covers the whole path since the last one, so nothing is skipped. */
	constexpr float SweepInterval = 0.02f;
}

UFPSGameplayAbility_Charge::UFPSGameplayAbility_Charge()
{
	ActivationPolicy = EFPSAbilityActivationPolicy::OnInputTriggered;

	FGameplayTagContainer AbilityAssetTags;
	AbilityAssetTags.AddTag(TAG_Ability_Locomotion_Movement);
	SetAssetTags(AbilityAssetTags);

	ActivationOwnedTags.AddTag(TAG_State_Charging);
	CancelOnTagsAdded.AddTag(TAG_Status_Rooted);   // Stunned and Dead come from the base

	CooldownDuration = FScalableFloat(6.f);
	CooldownTags.AddTag(TAG_Cooldown_Movement_Charge);
}

bool UFPSGameplayAbility_Charge::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	const ACharacter* Character = ActorInfo ? Cast<ACharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	if (!Character || !Character->GetCharacterMovement() || !Character->GetCapsuleComponent())
		return false;

	if (!bAllowInAir && Character->GetCharacterMovement()->IsFalling())
		return false;

	return Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

void UFPSGameplayAbility_Charge::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		return;
	}

	ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	if (!Character)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		return;
	}

	// Where the player looks, flattened. Control rotation travels with the moves, so server and client agree.
	ChargeDirection = FRotator(0.f, Character->GetControlRotation().Yaw, 0.f).Vector();

	// Plow through: both machines change the same collision, so the predicted movement matches.
	if (bPassThroughPawns)
	{
		UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
		SavedPawnResponse = Capsule->GetCollisionResponseToChannel(ECC_Pawn);
		Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
		bCollisionChanged = true;
	}

	UAbilityTask_ApplyRootMotionConstantForce* ChargeTask = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
		this,
		TEXT("Charge"),
		ChargeDirection,
		/*Strength=*/ChargeDistance / ChargeDuration,
		/*Duration=*/ChargeDuration,
		/*bIsAdditive=*/false,
		/*StrengthOverTime=*/nullptr,
		ERootMotionFinishVelocityMode::ClampVelocity,
		/*SetVelocityOnFinish=*/FVector::ZeroVector,
		/*ClampVelocityOnFinish=*/ExitSpeed,
		/*bEnableGravity=*/bApplyGravity);
	ChargeTask->OnFinish.AddDynamic(this, &UFPSGameplayAbility_Charge::OnChargeFinished);
	ChargeTask->ReadyForActivation();

	// Hits are server work: effects, damage and knock-ups on enemies are authoritative.
	if (ActorInfo->IsNetAuthority())
	{
		HitActors.Reset();
		LastSweepLocation = Character->GetActorLocation();
		GetWorld()->GetTimerManager().SetTimer(SweepTimerHandle, this, &UFPSGameplayAbility_Charge::SweepForHits, FPSCharge::SweepInterval, /*bLoop=*/true);
	}
}

void UFPSGameplayAbility_Charge::OnChargeFinished()
{
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
}

void UFPSGameplayAbility_Charge::SweepForHits()
{
	ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	UWorld* World = GetWorld();
	const UCapsuleComponent* Capsule = Character ? Character->GetCapsuleComponent() : nullptr;
	if (!Capsule || !SourceASC || !World)
		return;

	const FVector CurrentLocation = Character->GetActorLocation();
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius() + HitRadius, Capsule->GetScaledCapsuleHalfHeight());
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(FPSCharge), /*bTraceComplex=*/false, Character);

	// Object queries report every overlap along the path (no "blocking" stop), so one sweep catches a whole crowd.
	TArray<FHitResult> Hits;
	World->SweepMultiByObjectType(Hits, LastSweepLocation, CurrentLocation, FQuat::Identity,
		FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), Shape, QueryParams);
	LastSweepLocation = CurrentLocation;

	for (const FHitResult& Hit : Hits)
	{
		AActor* HitActor = Hit.GetActor();
		if (!HitActor || HitActors.Contains(HitActor))
			continue;   // once per enemy per charge

		UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(HitActor);
		if (!TargetASC || TargetASC == SourceASC || FPSTeams::AreAllies(Character, TargetASC->GetAvatarActor()))
			continue;   // walls, ourselves, teammates

		HitActors.Add(HitActor);
		ApplyImpact(*TargetASC, *HitActor);
	}
}

void UFPSGameplayAbility_Charge::ApplyImpact(UAbilitySystemComponent& TargetASC, AActor& TargetActor)
{
	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	if (!SourceASC)
		return;

	const int32 Level = GetAbilityLevel();

	// 1. Effects first (stun), so a target killed by the impact still got them in order.
	for (const TSubclassOf<UGameplayEffect>& EffectClass : HitEffects)
	{
		if (!EffectClass)
			continue;
		const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(EffectClass, Level);
		if (const FGameplayEffectSpec* Spec = SpecHandle.Data.Get())
			SourceASC->ApplyGameplayEffectSpecToTarget(*Spec, &TargetASC);
	}

	// 2. Impact damage through the normal pipeline (armor, invulnerability, kill events).
	const float Damage = ImpactDamage.GetValueAtLevel(Level);
	if (ImpactDamageEffect && Damage > 0.f)
	{
		const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(ImpactDamageEffect, Level);
		if (FGameplayEffectSpec* Spec = SpecHandle.Data.Get())
		{
			Spec->SetSetByCallerMagnitude(TAG_SetByCaller_Damage, Damage);
			SourceASC->ApplyGameplayEffectSpecToTarget(*Spec, &TargetASC);
		}
	}

	// 3. Knock-up (+ a push along the charge).
	FPSAttack::ApplyKnockback(&TargetActor, ChargeDirection * KnockForwardSpeed + FVector::UpVector * KnockUpSpeed);
}

void UFPSGameplayAbility_Charge::RestoreCollision()
{
	if (!bCollisionChanged)
		return;
	bCollisionChanged = false;

	const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	if (UCapsuleComponent* Capsule = Character ? Character->GetCapsuleComponent() : nullptr)
		Capsule->SetCollisionResponseToChannel(ECC_Pawn, SavedPawnResponse);
}

void UFPSGameplayAbility_Charge::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (IsEndAbilityValid(Handle, ActorInfo))
	{
		if (UWorld* World = GetWorld())
			World->GetTimerManager().ClearTimer(SweepTimerHandle);
		RestoreCollision();
		HitActors.Reset();
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
