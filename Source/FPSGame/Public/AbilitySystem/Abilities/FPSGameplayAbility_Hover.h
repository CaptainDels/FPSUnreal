#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/FPSGameplayAbility.h"   // UFPSGameplayAbility: base class
#include "ActiveGameplayEffectHandle.h"         // FActiveGameplayEffectHandle: by-value member
#include "AttributeSet.h"                       // FGameplayAttribute: by-value UPROPERTY
#include "GameplayAbilitySpecHandle.h"          // FGameplayAbilitySpecHandle
#include "Templates/SubclassOf.h"               // TSubclassOf
#include "FPSGameplayAbility_Hover.generated.h"

class UFPSCharacterMovementComponent;
class UGameplayEffect;
struct FGameplayAbilityActivationInfo;
struct FGameplayAbilityActorInfo;
struct FGameplayEventData;
struct FOnAttributeChangeData;

/** Jetpack hover: flying at constant altitude while active. Spends FuelAttribute through WhileHoveringEffects
 *  (periodic drain) and ends when it reaches 0 (server). OnInputTriggered = toggle, WhileInputActive = hold. */
UCLASS()
class FPSGAME_API UFPSGameplayAbility_Hover : public UFPSGameplayAbility
{
	GENERATED_BODY()

public:
	UFPSGameplayAbility_Hover();

protected:
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
		FGameplayTagContainer* OptionalRelevantTags) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	/** Toggle mode: a press while hovering stops it. */
	virtual void InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) override;

	/** The resource that keeps us up. Hover ends when it reaches 0. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Hover")
	FGameplayAttribute FuelAttribute;

	UPROPERTY(EditDefaultsOnly, Category = "FPS|Hover", meta = (ClampMin = "0"))
	float MinFuelToStart = 10.f;

	/** On: you must already be in the air (jump, then hover). */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Hover")
	bool bRequireAirborne = true;

	/** Applied while hovering, removed at the end: the fuel drain (periodic), a slow, etc. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Hover")
	TArray<TSubclassOf<UGameplayEffect>> WhileHoveringEffects;

private:
	UFPSCharacterMovementComponent* GetFPSMovement(const FGameplayAbilityActorInfo* ActorInfo) const;
	void SetHovering(bool bHovering) const;
	void OnFuelChanged(const FOnAttributeChangeData& ChangeData);

	TArray<FActiveGameplayEffectHandle> HoverEffectHandles;
	FDelegateHandle FuelChangedHandle;
};
