#include "AbilitySystem/Abilities/FPSGameplayAbility_Grapple.h"
#include "GameplayEffectTypes.h"
#include "Abilities/GameplayAbilityTypes.h"            // FGameplayAbilityActorInfo
#include "AbilitySystemComponent.h"                    // GetActiveEffects, GetActiveGameplayEffect, ModifyActiveEffectStartTime
#include "ActiveGameplayEffectHandle.h"                // FActiveGameplayEffectHandle
#include "CollisionQueryParams.h"                      // FCollisionQueryParams, FCollisionObjectQueryParams, SCENE_QUERY_STAT
#include "CollisionShape.h"                            // FCollisionShape
#include "Component/FPSCharacterMovementComponent.h"   // StartGrapple, StopGrapple, OnGrappleContact
#include "Engine/HitResult.h"                          // FHitResult
#include "Engine/World.h"                              // UWorld traces, GetTimeSeconds
#include "GameFramework/Character.h"                   // ACharacter
#include "GameplayEffect.h"                            // FGameplayEffectQuery, FActiveGameplayEffect
#include "GameplayTagContainer.h"                      // FGameplayTagContainer (asset tags)
#include "Helpers/FPSGameplayTags.h"                   // tags
#include "Interfaces/FPSCombatInterface.h"             // IFPSCombatInterface::GetAimRay
#include "TimerManager.h"                              // FTimerManager

namespace FPSGrapple
{
	/** Logic tick (hook flight + release checks). The physics runs every move in the movement component. */
	constexpr float TickInterval = 1.f / 60.f;

	/** The line counts as blocked only if something is this much closer than the anchor (the anchor's own surface isn't a block). */
	constexpr float LineBlockTolerance = 50.f;
}

UFPSGameplayAbility_Grapple::UFPSGameplayAbility_Grapple()
{
	ActivationPolicy = EFPSAbilityActivationPolicy::OnInputTriggered;

	FGameplayTagContainer AbilityAssetTags;
	AbilityAssetTags.AddTag(TAG_Ability_Locomotion_Movement);
	SetAssetTags(AbilityAssetTags);

	ActivationOwnedTags.AddTag(TAG_State_Grappling);
	CancelOnTagsAdded.AddTag(TAG_Status_Rooted);
	CancelOnTagsAdded.AddTag(TAG_Status_Silenced);   // Stunned and Dead come from the base

	CooldownDuration = FScalableFloat(12.f);
	CooldownTags.AddTag(TAG_Cooldown_Movement_Grapple);
}

UFPSCharacterMovementComponent* UFPSGameplayAbility_Grapple::GetFPSMovement() const
{
	const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	return Character ? Cast<UFPSCharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr;
}

bool UFPSGameplayAbility_Grapple::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	const ACharacter* Character = ActorInfo ? Cast<ACharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	if (!Character || !Cast<UFPSCharacterMovementComponent>(Character->GetCharacterMovement()))
		return false;

	return Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

bool UFPSGameplayAbility_Grapple::SweepWorld(const FVector& Start, const FVector& End, float Radius, FHitResult& OutHit) const
{
	const UWorld* World = GetWorld();
	if (!World)
		return false;

	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(FPSGrapple), /*bTraceComplex=*/false, GetAvatarActorFromActorInfo());
	return World->SweepSingleByObjectType(OutHit, Start, End, FQuat::Identity, ObjectParams, FCollisionShape::MakeSphere(Radius), QueryParams);
}

void UFPSGameplayAbility_Grapple::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))   // full cooldown, predicted
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		return;
	}
	
	

	UWorld* World = GetWorld();
	const IFPSCombatInterface* Combat = GetCombatInterfaceFromActorInfo();
	if (!Combat || !World)
	{
		FinishGrapple();
		return;
	}

	FVector AimOrigin, AimDirection;
	Combat->GetAimRay(AimOrigin, AimDirection);

	// Visuals: predicted on the owner, added by the server for everyone else, removed when the ability ends.
	FGameplayCueParameters CueParameters;
	CueParameters.Location = AimOrigin;
	CueParameters.Normal = AimDirection;
	CueParameters.Instigator = GetAvatarActorFromActorInfo();
	CueParameters.SourceObject = GetClass()->GetDefaultObject();   // stable across the network: gives the cue our tuning
	K2_AddGameplayCueWithParams(TAG_GameplayCue_Grapple, CueParameters, /*bRemoveOnAbilityEnd=*/true);
	
	// Pull tuning comes from THIS ability's data on every machine (the server never trusts client numbers).
	if (UFPSCharacterMovementComponent* Movement = GetFPSMovement())
		Movement->SetGrappleTuning(PullTuning, MaxRopeLength);

	if (ActorInfo->IsNetAuthority())
	{
		RefundCooldownIfMiss();

		if (!IsLocallyControlled())
		{
			// Remote player's copy: the client flies the hook and decides the release; we wait for its end.
			const float SafetyTime = MaxRopeLength / HookSpeed + MaxPullDuration + 1.f;
			World->GetTimerManager().SetTimer(ServerSafetyTimerHandle, this, &UFPSGameplayAbility_Grapple::FinishGrapple, SafetyTime, /*bLoop=*/false);
			return;
		}
	}

	if (!GetFPSMovement())
	{
		FinishGrapple();
		return;
	}

	// Controlling machine: launch the hook along the aim.
	HookOrigin = AimOrigin;
	HookDirection = AimDirection;
	HookDistance = 0.f;
	Phase = EFPSGrapplePhase::HookFlying;
	LastTickTime = World->GetTimeSeconds();
	World->GetTimerManager().SetTimer(TickTimerHandle, this, &UFPSGameplayAbility_Grapple::TickGrapple, FPSGrapple::TickInterval, /*bLoop=*/true);
}


void UFPSGameplayAbility_Grapple::RefundCooldownIfMiss()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	const IFPSCombatInterface* Combat = GetCombatInterfaceFromActorInfo();
	const UWorld* World = GetWorld();
	if (!ASC || !Combat || !World || MissRefundFraction <= 0.f)
		return;

	FVector Origin, Direction;
	Combat->GetAimRay(Origin, Direction);
	FHitResult Hit;
	if (SweepWorld(Origin, Origin + Direction * MaxRopeLength, HookRadius, Hit))
		return;   // something to hook: no refund

	// Miss: move the cooldown we just applied back in time by part of its duration.
	const float Refund = GetCooldownDurationSeconds(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo()) * MissRefundFraction;
	const float WorldTime = World->GetTimeSeconds();

	FActiveGameplayEffectHandle Latest;
	float LatestRemaining = -1.f;
	for (const FActiveGameplayEffectHandle& CooldownHandle : ASC->GetActiveEffects(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(CooldownTags)))
	{
		const FActiveGameplayEffect* Effect = ASC->GetActiveGameplayEffect(CooldownHandle);
		const float Remaining = Effect ? Effect->GetTimeRemaining(WorldTime) : -1.f;
		if (Remaining > LatestRemaining)
		{
			LatestRemaining = Remaining;
			Latest = CooldownHandle;
		}
	}

	if (Latest.IsValid() && Refund > 0.f)
		ASC->ModifyActiveEffectStartTime(Latest, -Refund);   // earlier start = less time remaining (replicates to the owner)
}

void UFPSGameplayAbility_Grapple::TickGrapple()
{
	const float Now = GetWorld()->GetTimeSeconds();
	const float DeltaTime = FMath::Max(Now - LastTickTime, 0.f);
	LastTickTime = Now;

	if (Phase == EFPSGrapplePhase::HookFlying)
		TickHookFlight(DeltaTime);
	else if (Phase == EFPSGrapplePhase::Pulling)
		TickPull(Now);
}

void UFPSGameplayAbility_Grapple::TickHookFlight(float DeltaTime)
{
	const float PreviousDistance = HookDistance;
	HookDistance = FMath::Min(HookDistance + HookSpeed * DeltaTime, MaxRopeLength);

	FHitResult Hit;
	if (SweepWorld(HookOrigin + HookDirection * PreviousDistance, HookOrigin + HookDirection * HookDistance, HookRadius, Hit))
	{
		Attach(Hit.ImpactPoint, LastTickTime);
		return;
	}

	if (HookDistance >= MaxRopeLength)
		FinishGrapple();   // miss: the server already refunded part of the cooldown
}

void UFPSGameplayAbility_Grapple::Attach(const FVector& Anchor, float Now)
{
	UFPSCharacterMovementComponent* Movement = GetFPSMovement();
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!Movement || !Avatar)
	{
		FinishGrapple();
		return;
	}

	Movement->StartGrapple(Anchor);   // next move: attach push + pull, recorded in the move packets
	InitialRopeDirection = (Anchor - Avatar->GetActorLocation()).GetSafeNormal();
	AttachTime = Now;
	Phase = EFPSGrapplePhase::Pulling;
	ContactHandle = Movement->OnGrappleContact.AddUObject(this, &UFPSGameplayAbility_Grapple::OnGrappleContact);
}

void UFPSGameplayAbility_Grapple::TickPull(float Now)
{
	const UFPSCharacterMovementComponent* Movement = GetFPSMovement();
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!Movement || !Avatar)
	{
		FinishGrapple();
		return;
	}

	const FVector Location = Avatar->GetActorLocation();
	const FVector ToAnchor = Movement->GetGrappleAnchor() - Location;
	const float Distance = ToAnchor.Size();

	const bool bArrived = Distance <= ArriveDistance;
	const bool bTimedOut = Now - AttachTime >= MaxPullDuration;
	const bool bSwungTooFar = Distance > UE_KINDA_SMALL_NUMBER
		&& FVector::DotProduct(InitialRopeDirection, ToAnchor / Distance) <= FMath::Cos(FMath::DegreesToRadians(BreakAngle));

	bool bLineBlocked = false;
	if (bReleaseWhenLineBlocked && !bArrived)
	{
		FHitResult Hit;
		bLineBlocked = SweepWorld(Location, Movement->GetGrappleAnchor(), /*Radius=*/1.f, Hit)
			&& Hit.Distance < Distance - FPSGrapple::LineBlockTolerance;
	}

	if (bArrived || bTimedOut || bSwungTooFar || bLineBlocked)
		FinishGrapple();   // momentum is kept: StopGrapple never touches velocity
}

void UFPSGameplayAbility_Grapple::OnGrappleContact()
{
	if (Phase == EFPSGrapplePhase::Pulling && GetWorld()->GetTimeSeconds() - AttachTime >= ContactGraceTime)
		FinishGrapple();   // touched a wall, an enemy or the floor
}

void UFPSGameplayAbility_Grapple::InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputPressed(Handle, ActorInfo, ActivationInfo);

	if (IsActive())
		FinishGrapple();   // press again = release
}

void UFPSGameplayAbility_Grapple::FinishGrapple()
{
	if (IsActive())
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
}

void UFPSGameplayAbility_Grapple::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (IsEndAbilityValid(Handle, ActorInfo))
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(TickTimerHandle);
			World->GetTimerManager().ClearTimer(ServerSafetyTimerHandle);
		}

		if (UFPSCharacterMovementComponent* Movement = GetFPSMovement())
		{
			Movement->OnGrappleContact.Remove(ContactHandle);
			if (IsLocallyControlled())
				Movement->StopGrapple();   // intent belongs to the controlling machine; the server follows the moves
		}

		ContactHandle.Reset();
		Phase = EFPSGrapplePhase::None;
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
