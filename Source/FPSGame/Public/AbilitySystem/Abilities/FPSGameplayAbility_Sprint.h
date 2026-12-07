#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/FPSGameplayAbility.h"   // UFPSGameplayAbility: base class
#include "GameplayAbilitySpecHandle.h"          // FGameplayAbilitySpecHandle: by-value parameter
#include "GameplayAbilitySpec.h"                // FGameplayAbilityActivationInfo: by-value parameter
#include "FPSGameplayAbility_Sprint.generated.h"

class UFPSCharacterMovementComponent;
struct FGameplayAbilityActorInfo;
struct FGameplayEventData;

/** Hold to sprint. Works for any ACharacter using UFPSCharacterMovementComponent (players and enemies).
 *  Only sets the sprint intent on the movement component; speed is computed there, in saved moves. */
UCLASS()
class FPSGAME_API UFPSGameplayAbility_Sprint : public UFPSGameplayAbility
{
	GENERATED_BODY()

public:
	UFPSGameplayAbility_Sprint();

protected:
	//~ UGameplayAbility interface
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
		FGameplayTagContainer* OptionalRelevantTags) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
	//~ End UGameplayAbility interface

private:
	static UFPSCharacterMovementComponent* GetFPSMovement(const FGameplayAbilityActorInfo* ActorInfo);
	void SetSprinting(bool bSprinting) const;
};
