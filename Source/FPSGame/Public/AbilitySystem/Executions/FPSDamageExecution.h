#pragma once

#include "CoreMinimal.h"
#include "GameplayEffectExecutionCalculation.h"  
#include "FPSDamageExecution.generated.h"

/** Turns SetByCaller.Damage into IncomingDamage on the target: friendly fire check, then armor mitigation. Server only. */
UCLASS()
class FPSGAME_API UFPSDamageExecution : public UGameplayEffectExecutionCalculation
{
	GENERATED_BODY()

public:
	UFPSDamageExecution();

	virtual void Execute_Implementation(const FGameplayEffectCustomExecutionParameters& ExecutionParams,
		FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const override;
};
