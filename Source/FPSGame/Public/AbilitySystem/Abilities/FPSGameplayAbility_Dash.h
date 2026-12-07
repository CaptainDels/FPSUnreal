#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/FPSGameplayAbility.h"   // UFPSGameplayAbility: base class
#include "GameplayAbilitySpecHandle.h"          // FGameplayAbilitySpecHandle: by-value parameter
#include "GameplayAbilitySpec.h"                // FGameplayAbilityActivationInfo: by-value parameter
#include "FPSGameplayAbility_Dash.generated.h"

class ACharacter;
struct FGameplayAbilityActorInfo;
struct FGameplayEventData;

/** Short burst of movement driven by predicted root motion. Any ACharacter can use it (class movement ability, enemy gap-closer). */
UCLASS()
class FPSGAME_API UFPSGameplayAbility_Dash : public UFPSGameplayAbility
{
	GENERATED_BODY()

public:
	UFPSGameplayAbility_Dash();

protected:
	//~ UGameplayAbility interface
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
		FGameplayTagContainer* OptionalRelevantTags) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	//~ End UGameplayAbility interface

private:
	UFUNCTION()
	void OnDashFinished();

	FVector ComputeDashDirection(const ACharacter& Character) const;

	UPROPERTY(EditDefaultsOnly, Category = "FPS|Dash", meta = (ClampMin = "0", Units = "cm"))
	float DashDistance = 800.f;

	UPROPERTY(EditDefaultsOnly, Category = "FPS|Dash", meta = (ClampMin = "0.05", Units = "s"))
	float DashDuration = 0.2f;

	/** Speed is clamped to this when the dash ends, so you don't keep the dash speed afterwards. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Dash", meta = (ClampMin = "0", Units = "cm/s"))
	float ExitSpeed = 600.f;

	UPROPERTY(EditDefaultsOnly, Category = "FPS|Dash")
	bool bAllowInAir = true;

	/** Off = the dash stays level, even in the air. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Dash")
	bool bApplyGravity = false;
};
