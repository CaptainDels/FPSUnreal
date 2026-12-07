#pragma once

#include "CoreMinimal.h"
#include "Helpers/FPSCollisionChannels.h"
#include "AbilitySystem/Attack/FPSAttackTypes.h"  
#include "FPSDelivery.generated.h"

class AActor;
class AFPSProjectile;
class UAbilitySystemComponent;
struct FHitResult;

/** Everything a projectile delivery needs to spawn its projectiles (server). */
struct FFPSProjectileSpawnContext
{
	AActor* Shooter = nullptr;
	UAbilitySystemComponent* SourceASC = nullptr;
	FVector Origin = FVector::ZeroVector;
	FVector Direction = FVector::ForwardVector;
	TArray<FFPSPreparedPayload> Payloads;
	/** Shooter's multipliers, snapshotted at fire time (1 = delivery base values). */
	float SpeedMultiplier = 1.f;
	float ExplosionRadiusMultiplier = 1.f;
	float SpreadMultiplier = 1.f;
};

/** How an attack reaches its targets. Instanced inside an FFPSAttackSpec. */
UCLASS(Abstract, EditInlineNew, DefaultToInstanced, CollapseCategories)
class FPSGAME_API UFPSDeliveryBase : public UObject
{
	GENERATED_BODY()

public:
	/** Instant: the firing machine traces (GatherHits) and sends hits. Not instant: the server spawns (SpawnProjectiles). */
	virtual bool IsInstant() const { return true; }

	/** Instant deliveries: called on the firing machine; the hits are sent to the server as target data.
 *  SpreadMultiplier scales SpreadAngle (aiming). */
	virtual void GatherHits(const AActor& Shooter, const FVector& Origin, const FVector& Direction, float SpreadMultiplier, TArray<FHitResult>& OutHits) const {}


	/** Projectile deliveries: called on the server with the client's aim ray. */
	virtual void SpawnProjectiles(const FFPSProjectileSpawnContext& Context) const {}

	/** Server-side sanity limits for hits reported by a client (instant deliveries). */
	virtual float GetMaxRange() const { return 0.f; }
	
	virtual int32 GetMaxHitsPerShot() const { return 0; }
	
	/** Full cone angle shots can deviate within (degrees). 0 = perfectly accurate. Used by the crosshair. */
	virtual float GetSpreadAngle() const { return 0.f; }
};

/** Instant line traces from the aim ray: rifles, pistols, shotguns (PelletCount > 1). */
UCLASS(meta = (DisplayName = "Hitscan"))
class FPSGAME_API UFPSDelivery_Hitscan : public UFPSDeliveryBase
{
	GENERATED_BODY()

public:
	virtual void GatherHits(const AActor& Shooter, const FVector& Origin, const FVector& Direction,
		float SpreadMultiplier, TArray<FHitResult>& OutHits) const override;
	virtual float GetMaxRange() const override { return Range; }
	virtual int32 GetMaxHitsPerShot() const override { return PelletCount; }
	virtual float GetSpreadAngle() const override { return SpreadAngle; }

	UPROPERTY(EditAnywhere, Category = "Hitscan", meta = (ClampMin = "1", Units = "cm"))
	float Range = 10000.f;

	/** Traces per shot. 1 = rifle, 8 = shotgun. */
	UPROPERTY(EditAnywhere, Category = "Hitscan", meta = (ClampMin = "1", ClampMax = "32"))
	int32 PelletCount = 1;

	/** Full cone angle each pellet can deviate within. 0 = perfectly accurate. */
	UPROPERTY(EditAnywhere, Category = "Hitscan", meta = (ClampMin = "0", ClampMax = "45", Units = "deg"))
	float SpreadAngle = 0.f;

	UPROPERTY(EditAnywhere, Category = "Hitscan")
	TEnumAsByte<ECollisionChannel> TraceChannel = FPSCollision::Weapon;

	/** Draw the traces (non-shipping builds only). */
	UPROPERTY(EditAnywhere, Category = "Debug")
	bool bDrawDebug = false;
};

/** Server-spawned projectiles (rockets, grenades…). Base speed/gravity/radius live here; the class is mesh + collision + VFX. */
UCLASS(meta = (DisplayName = "Projectile"))
class FPSGAME_API UFPSDelivery_Projectile : public UFPSDeliveryBase
{
	GENERATED_BODY()
public:
	virtual bool IsInstant() const override { return false; }
	virtual void SpawnProjectiles(const FFPSProjectileSpawnContext& Context) const override;
	virtual float GetSpreadAngle() const override { return SpreadAngle; }
	
	/** Look and collision size of the projectile. */
	UPROPERTY(EditAnywhere, Category = "Projectile")
	TSubclassOf<AFPSProjectile> ProjectileClass;
	
	/** Projectiles per shot (e.g. 3 for a triple rocket). */
	UPROPERTY(EditAnywhere, Category = "Projectile", meta = (ClampMin = "1", ClampMax = "16"))
	int32 ProjectileCount = 1;
	
	/** Full cone angle each projectile can deviate within. */
	UPROPERTY(EditAnywhere, Category = "Projectile", meta = (ClampMin = "0", ClampMax = "45", Units = "deg"))
	float SpreadAngle = 0.f;
	
	/** Base speed, × the shooter's ProjectileSpeedMultiplier. */
	UPROPERTY(EditAnywhere, Category = "Projectile", meta = (ClampMin = "1", Units = "cm/s"))
	float Speed = 3000.f;
	
	/** 0 = flies straight (rocket), 1 = normal gravity (grenade). */
	UPROPERTY(EditAnywhere, Category = "Projectile", meta = (ClampMin = "0"))
	float GravityScale = 0.f;
	
	/** Base blast radius, × the shooter's ExplosionRadiusMultiplier. 0 = direct hit only. */
	UPROPERTY(EditAnywhere, Category = "Projectile", meta = (ClampMin = "0", Units = "cm"))
	float ExplosionRadius = 300.f;
	
	/** Radial push at the blast center (velocity change, cm/s), fading toward the edge. Hits EVERY character in the
 *  radius (enemies, allies, you), regardless of payload target filters. 0 = none. */
	UPROPERTY(EditAnywhere, Category = "Projectile|Knockback", meta = (ClampMin = "0", Units = "cm/s"))
	float KnockbackStrength = 0.f;

	/** Extra upward push with the same falloff (lifts targets instead of sliding them). */
	UPROPERTY(EditAnywhere, Category = "Projectile|Knockback", meta = (ClampMin = "0", Units = "cm/s"))
	float KnockbackUpward = 0.f;

	/** Also push the shooter (grenade jumps). */
	UPROPERTY(EditAnywhere, Category = "Projectile|Knockback")
	bool bKnockbackInstigator = true;
	
	

};