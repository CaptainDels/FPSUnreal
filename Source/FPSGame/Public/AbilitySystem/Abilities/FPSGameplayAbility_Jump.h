#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/FPSGameplayAbility.h"   
#include "Abilities/GameplayAbilityTypes.h"     
#include "GameplayAbilitySpecHandle.h"         
#include "GameplayAbilitySpec.h"                
#include "FPSGameplayAbility_Jump.generated.h"

UCLASS()
class FPSGAME_API UFPSGameplayAbility_Jump : public UFPSGameplayAbility
{
	GENERATED_BODY()
public:
	UFPSGameplayAbility_Jump();
protected:
	// UGameplayAbility interface
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
		FGameplayTagContainer* OptionalRelevantTags) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;	
	
private:
	UFUNCTION()
	void OnLanded(FGameplayEventData Payload);
	void StartJump();
	void StopJump();
};
