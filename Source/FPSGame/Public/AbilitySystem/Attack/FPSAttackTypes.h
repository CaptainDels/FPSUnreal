#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"      
#include "ScalableFloat.h"             
#include "Helpers/FPSGameplayTags.h"   
#include "GameplayEffectTypes.h" 
#include "FPSAttackTypes.generated.h"

class UFPSDeliveryBase;
class UGameplayEffect;

/** Who a payload may be applied to, relative to the attacker. */
UENUM(BlueprintType)
enum class EFPSPayloadTargets : uint8
{
	/** Anyone who isn't an ally (includes yourself, so self-damage stays possible). */
	Enemies,
	/** Allies and yourself (heals, buffs on hit). */
	Allies,
	/** No filter. */
	Any
};

/** What one hit does: one effect, its SetByCaller magnitude, an optional proc chance. */
USTRUCT(BlueprintType)
struct FPSGAME_API FFPSHitPayload
{
	GENERATED_BODY()

	/** Applied to the hit target (GE_Damage, GE_Poison…). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSubclassOf<UGameplayEffect> Effect;

	/** Where the magnitude is stored on the spec; the effect's execution / modifier reads it there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (Categories = "SetByCaller"))
	FGameplayTag SetByCallerTag = TAG_SetByCaller_Damage;

	/** Value stored under SetByCallerTag (e.g. raw damage). Scales with ability level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FScalableFloat Magnitude = FScalableFloat(10.f);

	/** 0..1 chance this payload applies on a given hit (1 = always). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", ClampMax = "1"))
	float Chance = 1.f;
	
	/** Who this payload can affect. Default: enemies only (stakes, burns and debuffs never land on teammates). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EFPSPayloadTargets Targets = EFPSPayloadTargets::Enemies;
};

/** A complete attack: exactly one delivery (how it travels) + any number of payloads (what a hit does). */
USTRUCT(BlueprintType)
struct FPSGAME_API FFPSAttackSpec
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Instanced)
	TObjectPtr<UFPSDeliveryBase> Delivery;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (TitleProperty = "Effect"))
	TArray<FFPSHitPayload> Payloads;
	
	/** Applied to the ATTACKER on every shot, predicted (e.g. a stacking spin-up). Not filtered, not rolled. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<TSubclassOf<UGameplayEffect>> SelfEffects;
};

/** A payload turned into a ready-to-apply effect spec at fire time (server). Carried by projectiles. */
USTRUCT()
struct FPSGAME_API FFPSPreparedPayload
{
	GENERATED_BODY()
	
	UPROPERTY()
	
	FGameplayEffectSpecHandle Spec;
	UPROPERTY()
	float Chance = 1.f;
	
	UPROPERTY()
	EFPSPayloadTargets Targets = EFPSPayloadTargets::Enemies;
};

/** Final values of one projectile, computed at fire time (delivery base × shooter multipliers). */
USTRUCT()
struct FPSGAME_API FFPSProjectileParams
{
	GENERATED_BODY()
	
	UPROPERTY()
	float Speed = 3000.f;
	
	UPROPERTY()
	float GravityScale = 0.f;
	
	UPROPERTY()
	float ExplosionRadius = 300.f;
	
	UPROPERTY()
	float KnockbackStrength = 0.f;
	
	UPROPERTY()
	float KnockbackUpward = 0.f;
	
	UPROPERTY()
	bool bKnockbackInstigator = true;
};
