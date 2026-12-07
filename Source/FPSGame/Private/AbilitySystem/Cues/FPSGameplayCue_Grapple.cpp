#include "AbilitySystem/Cues/FPSGameplayCue_Grapple.h"
#include "AbilitySystem/Abilities/FPSGameplayAbility_Grapple.h"   // hook tuning from the ability (source object)
#include "CableComponent.h"                                       // UCableComponent
#include "CollisionQueryParams.h"                                 // FCollisionQueryParams, FCollisionObjectQueryParams
#include "CollisionShape.h"                                       // FCollisionShape
#include "Components/SceneComponent.h"                            // USceneComponent (root)
#include "Components/StaticMeshComponent.h"                       // UStaticMeshComponent
#include "Engine/HitResult.h"                                     // FHitResult
#include "UObject/UObjectGlobals.h"                               // FObjectInitializer

AFPSGameplayCue_Grapple::AFPSGameplayCue_Grapple(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;   // only ticks while a hook is out

	bAutoDestroyOnRemove = true;   // recycle after OnRemove…
	AutoDestroyDelay = 0.35f;      // …once the reel-back (≤ 2100 / 9000 s) has played

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("RopeStart"));

	HookMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HookMesh"));
	HookMesh->SetupAttachment(RootComponent);
	HookMesh->SetUsingAbsoluteLocation(true);   // the hook lives in world space, not at the rope start
	HookMesh->SetUsingAbsoluteRotation(true);
	HookMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HookMesh->SetCastShadow(false);

	Rope = CreateDefaultSubobject<UCableComponent>(TEXT("Rope"));
	Rope->SetupAttachment(RootComponent);
	Rope->bAttachEnd = true;
	Rope->CableWidth = 2.f;
	Rope->NumSegments = 12;
	Rope->SolverIterations = 4;
	Rope->bEnableStiffness = true;
	Rope->CableGravityScale = 0.3f;
	Rope->SetCastShadow(false);
}

FVector AFPSGameplayCue_Grapple::GetRopeStart() const
{
	const AActor* RopeOwnerActor = RopeOwner.Get();
	if (!RopeOwnerActor)
		return GetActorLocation();
	FVector EyeLocation;
	FRotator EyeRotation;
	RopeOwnerActor->GetActorEyesViewPoint(EyeLocation, EyeRotation);   // owner: camera; others: replicated aim
	return EyeLocation + EyeRotation.RotateVector(RopeStartOffset);
}

bool AFPSGameplayCue_Grapple::SweepWorld(const FVector& Start, const FVector& End, FHitResult& OutHit) const
{
	const UWorld* World = GetWorld();
	if (!World)
		return false;

	// Same query as UFPSGameplayAbility_Grapple: world geometry only, never pawns.
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(FPSGrappleCue), /*bTraceComplex=*/false, RopeOwner.Get());
	QueryParams.AddIgnoredActor(this);
	return World->SweepSingleByObjectType(OutHit, Start, End, FQuat::Identity, ObjectParams, FCollisionShape::MakeSphere(HookRadius), QueryParams);
}

void AFPSGameplayCue_Grapple::SetHookVisible(bool bVisible)
{
	HookMesh->SetVisibility(bVisible);
	Rope->SetVisibility(bVisible);
}

bool AFPSGameplayCue_Grapple::OnActive_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters)
{
	RopeOwner = MyTarget;

	// Tuning comes from the ability that fired (its class default object travels in the cue parameters).
	if (const UFPSGameplayAbility_Grapple* Grapple = Cast<UFPSGameplayAbility_Grapple>(Parameters.SourceObject.Get()))
	{
		HookSpeed     = Grapple->GetHookSpeed();
		MaxRopeLength = Grapple->GetMaxRopeLength();
		HookRadius    = Grapple->GetHookRadius();
	}
	else
	{
		HookSpeed     = FallbackHookSpeed;
		MaxRopeLength = FallbackMaxRopeLength;
		HookRadius    = FallbackHookRadius;
	}

	HookOrigin = Parameters.Location;
	HookDirection = FVector(Parameters.Normal).GetSafeNormal();
	if (HookDirection.IsNearlyZero() && MyTarget)
		HookDirection = MyTarget->GetActorForwardVector();

	HookDistance = 0.f;
	TipLocation = HookOrigin;
	Phase = EFPSGrappleCuePhase::Flying;

	SetActorLocation(GetRopeStart());
	HookMesh->SetWorldLocationAndRotation(TipLocation, HookDirection.Rotation());
	Rope->SetAttachEndToComponent(HookMesh);
	Rope->CableLength = 10.f;
	SetHookVisible(true);
	SetActorTickEnabled(true);

	return Super::OnActive_Implementation(MyTarget, Parameters);
}

bool AFPSGameplayCue_Grapple::OnRemove_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters)
{
	if (Phase != EFPSGrappleCuePhase::Idle)
		Phase = EFPSGrappleCuePhase::Retracting;   // reel back from wherever the hook is

	return Super::OnRemove_Implementation(MyTarget, Parameters);
}

void AFPSGameplayCue_Grapple::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Phase == EFPSGrappleCuePhase::Idle)
		return;

	const FVector RopeStart = GetRopeStart();
	SetActorLocation(RopeStart);   // the rope's start follows the character's hand/eyes

	switch (Phase)
	{
	case EFPSGrappleCuePhase::Flying:
	{
		const float PreviousDistance = HookDistance;
		HookDistance = FMath::Min(HookDistance + HookSpeed * DeltaSeconds, MaxRopeLength);

		FHitResult Hit;
		if (SweepWorld(HookOrigin + HookDirection * PreviousDistance, HookOrigin + HookDirection * HookDistance, Hit))
		{
			TipLocation = Hit.ImpactPoint;
			Phase = EFPSGrappleCuePhase::Attached;
		}
		else
		{
			TipLocation = HookOrigin + HookDirection * HookDistance;
			if (HookDistance >= MaxRopeLength)
				Phase = EFPSGrappleCuePhase::Retracting;   // miss
		}
		break;
	}
	case EFPSGrappleCuePhase::Retracting:
	{
		const FVector ToStart = RopeStart - TipLocation;
		const float Distance = ToStart.Size();
		const float Step = RetractSpeed * DeltaSeconds;
		if (Distance <= Step)
		{
			SetHookVisible(false);
			Phase = EFPSGrappleCuePhase::Idle;
			SetActorTickEnabled(false);
			return;
		}
		TipLocation += ToStart / Distance * Step;
		break;
	}
	default:
		break;   // Attached: the tip stays on the anchor
	}

	const FVector RopeVector = TipLocation - RopeStart;
	if (!RopeVector.IsNearlyZero())
		HookMesh->SetWorldLocationAndRotation(TipLocation, RopeVector.Rotation());

	const float Slack = Phase == EFPSGrappleCuePhase::Attached ? 1.f : SlackFactor;
	Rope->CableLength = FMath::Max(RopeVector.Size() * Slack, 10.f);
}

bool AFPSGameplayCue_Grapple::Recycle()
{
	const bool bRecycled = Super::Recycle();
	Phase = EFPSGrappleCuePhase::Idle;   // pooled actors are reused: never carry state into the next grapple
	RopeOwner.Reset();
	SetActorTickEnabled(false);
	return bRecycled;
}
