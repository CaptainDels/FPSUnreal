#include "AbilitySystem/Attack/FPSDelivery.h"

#include "CollisionQueryParams.h"   // FCollisionQueryParams, SCENE_QUERY_STAT
#include "DrawDebugHelpers.h"       // DrawDebugLine
#include "Engine/HitResult.h"       // FHitResult
#include "Actors/FPSProjectile.h"       // AFPSProjectile: SpawnActorDeferred, InitProjectile
#include "GameFramework/Pawn.h"         // APawn (projectile instigator)
#include "Engine/EngineTypes.h"         // ESpawnActorCollisionHandlingMethod


void UFPSDelivery_Hitscan::GatherHits(const AActor& Shooter, const FVector& Origin, const FVector& Direction, float SpreadMultiplier, TArray<FHitResult>& OutHits) const
{
	UWorld* World = Shooter.GetWorld();
	if (!World)
		return;

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(FPSHitscan), /*bTraceComplex=*/false, &Shooter);
	QueryParams.bReturnPhysicalMaterial = true;   // surface type for impact effects later

	const float HalfConeRadians = FMath::DegreesToRadians(SpreadAngle * FMath::Max(SpreadMultiplier, 0.f) * 0.5f);

	for (int32 Pellet = 0; Pellet < PelletCount; ++Pellet)
	{
		const FVector ShotDirection = HalfConeRadians > 0.f ? FMath::VRandCone(Direction, HalfConeRadians) : Direction;
		const FVector TraceEnd = Origin + ShotDirection * Range;

		FHitResult Hit;
		const bool bHit = World->LineTraceSingleByChannel(Hit, Origin, TraceEnd, TraceChannel, QueryParams);
		if (bHit)
			OutHits.Add(Hit);

#if ENABLE_DRAW_DEBUG
		if (bDrawDebug)
			DrawDebugLine(World, Origin, bHit ? Hit.ImpactPoint : TraceEnd, bHit ? FColor::Red : FColor::Green, false, 1.f, 0, 0.5f);
#endif
	}
}


void UFPSDelivery_Projectile::SpawnProjectiles(const FFPSProjectileSpawnContext& Context) const
{
	UWorld* World = Context.Shooter ? Context.Shooter->GetWorld() : nullptr;
	if (!World || !ProjectileClass)
		return;
	FFPSProjectileParams Params;
	Params.Speed = Speed * Context.SpeedMultiplier;
	Params.GravityScale = GravityScale;
	Params.ExplosionRadius = ExplosionRadius * Context.ExplosionRadiusMultiplier;
	Params.KnockbackStrength = KnockbackStrength;
	Params.KnockbackUpward = KnockbackUpward;
	Params.bKnockbackInstigator = bKnockbackInstigator;
	const float HalfConeRadians = FMath::DegreesToRadians(SpreadAngle * FMath::Max(Context.SpreadMultiplier, 0.f) * 0.5f);
	for (int32 Index = 0; Index < ProjectileCount; ++Index)
	{
		const FVector Direction = HalfConeRadians > 0.f ? FMath::VRandCone(Context.Direction, HalfConeRadians) : Context.Direction;
		const FTransform SpawnTransform(Direction.Rotation(), Context.Origin);
		AFPSProjectile* Projectile = World->SpawnActorDeferred<AFPSProjectile>(ProjectileClass, SpawnTransform,
			/*Owner=*/Context.Shooter, /*Instigator=*/Cast<APawn>(Context.Shooter), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Projectile)
			continue;
		Projectile->InitProjectile(Context.SourceASC, Context.Payloads, Params);
		Projectile->FinishSpawning(SpawnTransform);
	}
}
