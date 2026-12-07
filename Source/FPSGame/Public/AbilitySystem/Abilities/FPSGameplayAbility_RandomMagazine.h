#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/FPSGameplayAbility.h"   // UFPSGameplayAbility: base class
#include "GameplayAbilitySpecHandle.h"          // FGameplayAbilitySpecHandle
#include "FPSGameplayAbility_RandomMagazine.generated.h"

class UFPSWeaponModifierDefinition;
struct FGameplayAbilityActivationInfo;
struct FGameplayAbilityActorInfo;
struct FGameplayEventData;

/** Passive: on Event.Weapon.Reload (sent when the first new round goes in), loads a random shell type from ShellPool
 *  into the loadout's magazine slot. Server only. */
UCLASS()
class FPSGAME_API UFPSGameplayAbility_RandomMagazine : public UFPSGameplayAbility
{
	GENERATED_BODY()

public:
	UFPSGameplayAbility_RandomMagazine();

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	/** Possible shell types (weapon modifier assets: payloads, delivery override, stat effects). */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Shells")
	TArray<TObjectPtr<const UFPSWeaponModifierDefinition>> ShellPool;

	/** Never roll the same shell type twice in a row (when the pool has more than one). */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Shells")
	bool bNeverRepeat = true;
};
