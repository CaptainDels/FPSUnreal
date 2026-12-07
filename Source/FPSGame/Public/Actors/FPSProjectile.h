#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"                   // AActor: base class
#include "AbilitySystem/Attack/FPSAttackTypes.h"   // FFPSPreparedPayload, FFPSProjectileParams: by-value UPROPERTYs
#include "Engine/NetSerialization.h"               // FVector_NetQuantize (RPC parameter)
#include "FPSProjectile.generated.h"

class UAbilitySystemComponent;
class UProjectileMovementComponent;
class USphereComponent;
class FLifetimeProperty;
struct FHitResult;

/** Replicated projectile: carries a shot's prepared payloads and final params, applies them on impact (server).
 *  The Blueprint only defines look, collision size and explosion VFX; numbers come from the delivery. */
UCLASS()
class FPSGAME_API AFPSProjectile : public AActor
{
	GENERATED_BODY()

public:
	AFPSProjectile();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Simulated proxies: use the server's velocity (AActor's default ignores it for non-physics actors). */
	virtual void PostNetReceiveVelocity(const FVector& NewVelocity) override;

	/** Server, between SpawnActorDeferred and FinishSpawning. */
	void InitProjectile(UAbilitySystemComponent* InSourceASC, const TArray<FFPSPreparedPayload>& InPayloads, const FFPSProjectileParams& InParams);

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnProjectileStop(const FHitResult& ImpactResult);

	UFUNCTION()
	void OnRep_Params();

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_OnExploded(FVector_NetQuantize Location, float Radius);

	/** Blueprint hook for explosion VFX/sound (all machines). */
	UFUNCTION(BlueprintImplementableEvent, Category = "FPS|Projectile", meta = (DisplayName = "On Exploded"))
	void K2_OnExploded(FVector Location, float Radius);

	UPROPERTY(VisibleAnywhere, Category = "FPS|Projectile")
	TObjectPtr<USphereComponent> CollisionComponent;

	UPROPERTY(VisibleAnywhere, Category = "FPS|Projectile")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	/** Off: the shooter is never hit by its own projectile (direct or blast). */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Projectile")
	bool bDamageInstigator = false;

private:
	void ApplyParamsToMovement();
	void Explode(const FHitResult& ImpactHit);
	bool CanAffect(const AActor* Actor) const;

	/** Final speed/gravity/radius of this shot. Sent once to clients at spawn. */
	UPROPERTY(ReplicatedUsing = OnRep_Params)
	FFPSProjectileParams Params;

	/** Server only: the shot's payloads, snapshotted when fired. */
	UPROPERTY()
	TArray<FFPSPreparedPayload> Payloads;

	TWeakObjectPtr<UAbilitySystemComponent> SourceASC;
	bool bExploded = false;
};
