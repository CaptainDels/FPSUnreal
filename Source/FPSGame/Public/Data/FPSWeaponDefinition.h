#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"                      // UPrimaryDataAsset: base class
#include "AbilitySystem/Attack/FPSAttackTypes.h"   // FFPSAttackSpec: by-value UPROPERTY
#include "Data/FPSWeaponProceduralAnimData.h"      // UFPSWeaponProceduralAnimData (GetProceduralAnim reads its Settings inline)
#include "FPSWeaponDefinition.generated.h"

class UFPSAbilitySet;
class UFPSWeaponVisualData;
struct FFPSWeaponProceduralAnimSettings;

/** Spread that grows with sustained hip fire and recovers when you stop. Final cone = SpreadMultiplier × (1 + bloom). */
USTRUCT(BlueprintType)
struct FPSGAME_API FFPSSpreadBloom
{
	GENERATED_BODY()
	/** Bloom added per hip-fire shot (0.15 = the cone grows by 15 % of its base). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread Bloom", meta = (ClampMin = "0"))
	float PerShot = 0.15f;
	/** Cap of the bloom (1 = the cone at most doubles). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread Bloom", meta = (ClampMin = "0"))
	float Max = 1.f;
	/** Share of PerShot added by an AIMED shot (0 = aimed fire never blooms). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread Bloom", meta = (ClampMin = "0", ClampMax = "1"))
	float AimMultiplier = 0.f;
	/** Time after the last shot before the bloom starts shrinking. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread Bloom", meta = (ClampMin = "0", Units = "s"))
	float RecoveryDelay = 0.12f;
	/** Bloom removed per second once recovering (2 = a full +100 % gone in 0.5 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread Bloom", meta = (ClampMin = "0"))
	float RecoveryRate = 2.f;
	
	/** Extra spread at full movement, as a share of the base cone (0.5 = +50 %).
	 *  Scaled by the share of the CURRENT max speed: speed buffs / slows don't change it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread Bloom|Movement", meta = (ClampMin = "0"))
	float MovingSpread = 0.5f;
	
	/** Extra spread while airborne (jump, fall), replaces MovingSpread there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread Bloom|Movement", meta = (ClampMin = "0"))
	float AirborneSpread = 0.8f;
	
	/** Share of the movement / airborne spread kept while aiming. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread Bloom|Movement", meta = (ClampMin = "0", ClampMax = "1"))
	float MovementAimMultiplier = 0.3f;
};

/** A class's weapon: its base attack and the abilities/stats that come with it. Modifiers change it during the run.
 *  Looks and feel live in their own (shareable) data assets. */
UCLASS(BlueprintType, Const)
class FPSGAME_API UFPSWeaponDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display")
	FText DisplayName;

	/** Base attack before any run modifier: one delivery + its payloads. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack")
	FFPSAttackSpec AttackSpec;
	
	/** How sustained hip fire widens the spread. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack")
	FFPSSpreadBloom SpreadBloom;
	
	/** Weapon abilities (fire, aim, reload) and the weapon stats init effect. Granted together with the class. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Abilities")
	TArray<TObjectPtr<const UFPSAbilitySet>> AbilitySets;

	/** How this weapon looks (meshes, weapon AnimBP and animation table, spare magazine). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visual")
	TObjectPtr<const UFPSWeaponVisualData> VisualData;

	/** How this weapon moves in first person and kicks the view. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<const UFPSWeaponProceduralAnimData> ProceduralAnimData;

	/** Null if no visual data is set. */
	const UFPSWeaponVisualData* GetVisual() const { return VisualData; }

	/** Null if no procedural data is set (callers fall back to defaults). */
	const FFPSWeaponProceduralAnimSettings* GetProceduralAnim() const { return ProceduralAnimData ? &ProceduralAnimData->Settings : nullptr; }
};
