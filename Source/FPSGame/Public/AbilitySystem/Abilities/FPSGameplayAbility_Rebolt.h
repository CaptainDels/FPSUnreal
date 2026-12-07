#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/FPSGameplayAbility.h"   // UFPSGameplayAbility: base class
#include "GameplayAbilitySpecHandle.h"          // FGameplayAbilitySpecHandle
#include "FPSGameplayAbility_Rebolt.generated.h"

struct FGameplayAbilityActivationInfo;
struct FGameplayAbilityActorInfo;
struct FGameplayEventData;

/** Chambers the next round (bolt-action, pump…): blocks Fire for 1 / FireRate. Started by Fire after a shot that
 *  leaves ammo (GA_Fire PostFireAbilityTags). Never interrupted (except by death), so a round is always chambered. */
UCLASS()
class FPSGAME_API UFPSGameplayAbility_Rebolt : public UFPSGameplayAbility
{
	GENERATED_BODY()

public:
	UFPSGameplayAbility_Rebolt();

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	
	

	/** Seconds, used only when the owner has no FireRate attribute. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Rebolt", meta = (ClampMin = "0.05", Units = "s"))
	float FallbackDuration = 1.f;

private:
	UFUNCTION()
	void OnReboltFinished();

	float GetReboltDuration() const;
};
