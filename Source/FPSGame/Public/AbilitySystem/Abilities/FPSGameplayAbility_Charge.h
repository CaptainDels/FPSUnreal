#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/FPSGameplayAbility.h"   // UFPSGameplayAbility: base class
#include "Engine/EngineTypes.h"                 // ECollisionResponse
#include "Engine/TimerHandle.h"                 // FTimerHandle: by-value member
#include "GameplayAbilitySpecHandle.h"          // FGameplayAbilitySpecHandle
#include "ScalableFloat.h"                      // FScalableFloat: by-value UPROPERTY
#include "Templates/SubclassOf.h"               // TSubclassOf
#include "FPSGameplayAbility_Charge.generated.h"

class AActor;
class UAbilitySystemComponent;
class UGameplayEffect;
struct FGameplayAbilityActivationInfo;
struct FGameplayAbilityActorInfo;
struct FGameplayEventData;

/** Predicted root-motion charge along the view direction. Passes through pawns; the server hits every enemy
 *  in the path once: effects (stun), impact damage, knock-up. Any ACharacter can use it. */
UCLASS()
class FPSGAME_API UFPSGameplayAbility_Charge : public UFPSGameplayAbility
{
	GENERATED_BODY()

public:
	UFPSGameplayAbility_Charge();

protected:
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
		FGameplayTagContainer* OptionalRelevantTags) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	// ---------- Movement ----------
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Charge|Movement", meta = (ClampMin = "0", Units = "cm"))
	float ChargeDistance = 1200.f;

	UPROPERTY(EditDefaultsOnly, Category = "FPS|Charge|Movement", meta = (ClampMin = "0.05", Units = "s"))
	float ChargeDuration = 0.5f;

	/** Speed is clamped to this when the charge ends. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Charge|Movement", meta = (ClampMin = "0", Units = "cm/s"))
	float ExitSpeed = 600.f;

	UPROPERTY(EditDefaultsOnly, Category = "FPS|Charge|Movement")
	bool bAllowInAir = true;

	/** On: falls normally while charging in the air. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Charge|Movement")
	bool bApplyGravity = true;

	/** On: overlaps pawns instead of being stopped by the first one ("plow through"). */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Charge|Movement")
	bool bPassThroughPawns = true;

	// ---------- Impact ----------
	/** Added to the capsule radius for hit detection. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Charge|Impact", meta = (ClampMin = "0", Units = "cm"))
	float HitRadius = 40.f;

	/** Applied to every enemy hit (e.g. GE_Stunned). */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Charge|Impact")
	TArray<TSubclassOf<UGameplayEffect>> HitEffects;

	/** GE_Damage; receives SetByCaller.Damage = ImpactDamage. Empty = no damage. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Charge|Impact")
	TSubclassOf<UGameplayEffect> ImpactDamageEffect;

	UPROPERTY(EditDefaultsOnly, Category = "FPS|Charge|Impact")
	FScalableFloat ImpactDamage = FScalableFloat(30.f);

	UPROPERTY(EditDefaultsOnly, Category = "FPS|Charge|Impact", meta = (Units = "cm/s"))
	float KnockUpSpeed = 700.f;

	UPROPERTY(EditDefaultsOnly, Category = "FPS|Charge|Impact", meta = (Units = "cm/s"))
	float KnockForwardSpeed = 300.f;

private:
	UFUNCTION()
	void OnChargeFinished();

	/** Server: sweeps from the last position to the current one and hits new enemies. */
	void SweepForHits();
	void ApplyImpact(UAbilitySystemComponent& TargetASC, AActor& TargetActor);
	void RestoreCollision();

	TSet<TWeakObjectPtr<AActor>> HitActors;
	FVector ChargeDirection = FVector::ForwardVector;
	FVector LastSweepLocation = FVector::ZeroVector;
	FTimerHandle SweepTimerHandle;
	ECollisionResponse SavedPawnResponse = ECR_Block;
	bool bCollisionChanged = false;
};
