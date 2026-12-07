#include "Actors/FPSProjectile.h"

#include "AbilitySystem/Attack/FPSAttackHelpers.h"        // FPSAttack::ApplyPayloadsToHit
#include "AbilitySystemComponent.h"                       // UAbilitySystemComponent
#include "CollisionQueryParams.h"                         // FCollisionQueryParams, FCollisionObjectQueryParams, SCENE_QUERY_STAT
#include "CollisionShape.h"                               // FCollisionShape
#include "Components/SphereComponent.h"                   // USphereComponent
#include "DrawDebugHelpers.h"                             // DrawDebugSphere
#include "Engine/CollisionProfile.h"                      // UCollisionProfile::BlockAllDynamic_ProfileName
#include "Engine/HitResult.h"                             // FHitResult
#include "Engine/OverlapResult.h"                         // FOverlapResult
#include "Engine/World.h"                                 // UWorld::OverlapMultiByObjectType
#include "GameFramework/ProjectileMovementComponent.h"    // UProjectileMovementComponent
#include "Components/PrimitiveComponent.h" 
#include "Helpers/FPSCollisionChannels.h" 
#include "Net/UnrealNetwork.h"                            // DOREPLIFETIME_CONDITION

AFPSProjectile::AFPSProjectile()
{
	bReplicates = true;
	SetReplicatingMovement(true);
	InitialLifeSpan = 8.f;   // safety: never fly forever

	CollisionComponent = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	CollisionComponent->InitSphereRadius(10.f);
	CollisionComponent->SetCollisionProfileName(FPSCollision::ProjectileProfile);
	RootComponent = CollisionComponent;

	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->UpdatedComponent = CollisionComponent;
	ProjectileMovement->MaxSpeed = 0.f;   // no cap: speed comes from the delivery × modifiers
	ProjectileMovement->bRotationFollowsVelocity = true;
	ProjectileMovement->bShouldBounce = false;
	ApplyParamsToMovement();              // defaults, overwritten by InitProjectile / OnRep_Params
}

void AFPSProjectile::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AFPSProjectile, Params, COND_InitialOnly);   // fixed for the projectile's whole life
}

void AFPSProjectile::InitProjectile(UAbilitySystemComponent* InSourceASC, const TArray<FFPSPreparedPayload>& InPayloads, const FFPSProjectileParams& InParams)
{
	SourceASC = InSourceASC;
	Payloads = InPayloads;
	Params = InParams;
	ApplyParamsToMovement();   // before FinishSpawning: InitializeComponent launches at InitialSpeed
}

void AFPSProjectile::ApplyParamsToMovement()
{
	ProjectileMovement->InitialSpeed = Params.Speed;
	ProjectileMovement->ProjectileGravityScale = Params.GravityScale;
}

void AFPSProjectile::OnRep_Params()
{
	ProjectileMovement->ProjectileGravityScale = Params.GravityScale;   // speed arrives through PostNetReceiveVelocity
}

void AFPSProjectile::PostNetReceiveVelocity(const FVector& NewVelocity)
{
	Super::PostNetReceiveVelocity(NewVelocity);

	if (!NewVelocity.IsNearlyZero())   // zero = exploded on the server; the hide/destroy handles that
		ProjectileMovement->Velocity = NewVelocity;
}

void AFPSProjectile::BeginPlay()
{
	Super::BeginPlay();

	if (AActor* InstigatorActor = GetInstigator())
		CollisionComponent->IgnoreActorWhenMoving(InstigatorActor, true);   // don't explode in the shooter's face

	if (HasAuthority())
		ProjectileMovement->OnProjectileStop.AddDynamic(this, &AFPSProjectile::OnProjectileStop);
}

void AFPSProjectile::OnProjectileStop(const FHitResult& ImpactResult)
{
	Explode(ImpactResult);
}

bool AFPSProjectile::CanAffect(const AActor* Actor) const
{
	return Actor && (bDamageInstigator || Actor != GetInstigator());
}

void AFPSProjectile::Explode(const FHitResult& ImpactHit)
{
	if (bExploded || !HasAuthority())
		return;
	bExploded = true;

	const FVector Location = ImpactHit.bBlockingHit ? FVector(ImpactHit.ImpactPoint) : GetActorLocation();
	const float Radius = Params.ExplosionRadius;

	// Everyone in the blast, once per actor (shared by payloads and knockback).
	struct FBlastTarget { AActor* Actor; UPrimitiveComponent* Component; };
	TArray<FBlastTarget> BlastTargets;
	if (Radius > 0.f)
	{
		TArray<FOverlapResult> Overlaps;
		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(FPSProjectileExplosion), /*bTraceComplex=*/false, this);
		GetWorld()->OverlapMultiByObjectType(Overlaps, Location, FQuat::Identity,
			FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), FCollisionShape::MakeSphere(Radius), QueryParams);

		TSet<const AActor*> Seen;
		for (const FOverlapResult& Overlap : Overlaps)
		{
			AActor* Actor = Overlap.GetActor();
			if (Actor && !Seen.Contains(Actor))
			{
				Seen.Add(Actor);
				BlastTargets.Add({ Actor, Overlap.GetComponent() });
			}
		}
	}

	// 1. Payloads: direct hit + blast. Team filters apply inside ApplyPayloadsToHit; instigator per bDamageInstigator.
	if (UAbilitySystemComponent* Source = SourceASC.Get())
	{
		TSet<const AActor*> AlreadyAffected;

		const AActor* DirectActor = ImpactHit.GetActor();
		if (DirectActor && CanAffect(DirectActor))
		{
			FPSAttack::ApplyPayloadsToHit(*Source, Payloads, ImpactHit);
			AlreadyAffected.Add(DirectActor);
		}

		for (const FBlastTarget& Target : BlastTargets)
		{
			if (AlreadyAffected.Contains(Target.Actor) || !CanAffect(Target.Actor))
				continue;
			AlreadyAffected.Add(Target.Actor);

			const FVector Normal = (Target.Actor->GetActorLocation() - Location).GetSafeNormal();
			FPSAttack::ApplyPayloadsToHit(*Source, Payloads, FHitResult(Target.Actor, Target.Component, Location, Normal));
		}
	}

	// 2. Knockback: EVERY character in range (enemies, allies, optionally the shooter). Payload filters don't apply.
	if (Params.KnockbackStrength > 0.f || Params.KnockbackUpward > 0.f)
	{
		TArray<AActor*> ToPush;
		if (AActor* DirectActor = ImpactHit.GetActor())
			ToPush.Add(DirectActor);
		for (const FBlastTarget& Target : BlastTargets)
			ToPush.AddUnique(Target.Actor);

		for (AActor* Actor : ToPush)
		{
			if (!Actor || (Actor == GetInstigator() && !Params.bKnockbackInstigator))
				continue;

			const FVector ToTarget = Actor->GetActorLocation() - Location;
			// Full push at the center, 20% at the edge (anything overlapping the blast feels it).
			const float Falloff = Radius > 0.f ? FMath::Clamp(1.f - ToTarget.Size() / Radius, 0.2f, 1.f) : 1.f;
			const FVector Push = ToTarget.GetSafeNormal() * Params.KnockbackStrength * Falloff
				+ FVector::UpVector * Params.KnockbackUpward * Falloff;
			FPSAttack::ApplyKnockback(Actor, Push);   // non-characters (dummies, walls) are ignored inside
		}
	}

	Multicast_OnExploded(Location, Radius);

	// Stop and hide now; destroy a moment later so the unreliable multicast still goes out with the actor's channel.
	ProjectileMovement->StopMovementImmediately();
	CollisionComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetActorHiddenInGame(true);
	SetLifeSpan(0.2f);
}


void AFPSProjectile::Multicast_OnExploded_Implementation(FVector_NetQuantize Location, float Radius)
{
#if ENABLE_DRAW_DEBUG
	DrawDebugSphere(GetWorld(), Location, FMath::Max(Radius, 20.f), 16, FColor::Orange, false, 1.f);
#endif
	K2_OnExploded(Location, Radius);
}
