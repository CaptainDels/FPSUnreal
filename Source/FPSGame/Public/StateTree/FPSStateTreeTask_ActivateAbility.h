#pragma once

#include "CoreMinimal.h"
#include "Tasks/StateTreeAITask.h"     // FStateTreeAIActionTaskBase: base struct
#include "GameplayTagContainer.h"      // FGameplayTagContainer: by-value UPROPERTY
#include "FPSStateTreeTask_ActivateAbility.generated.h"

class AAIController;
struct FStateTreeExecutionContext;
struct FStateTreeTransitionResult;

USTRUCT()
struct FPSGAME_API FFPSStateTreeActivateAbilityTaskInstanceData
{
	GENERATED_BODY()

	/** Bound automatically to the schema's AIController. */
	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AAIController> AIController = nullptr;

	/** Abilities to activate, matched against their asset tags (e.g. Ability.Action.Fire). */
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (Categories = "Ability"))
	FGameplayTagContainer AbilityTags;

	/** On: keep trying every tick while the state is active (cooldowns set the pace). Off: one attempt, then finish. */
	UPROPERTY(EditAnywhere, Category = "Parameter")
	bool bRepeat = true;
};

/** Asks the pawn's ASC to activate abilities by tag. The AI decides *when*; GAS decides *whether* (cooldown, cost, Stunned…). */
USTRUCT(meta = (DisplayName = "FPS Activate Ability", Category = "AI|Action"))
struct FPSGAME_API FFPSStateTreeTask_ActivateAbility : public FStateTreeAIActionTaskBase
{
	GENERATED_BODY()

	using FInstanceDataType = FFPSStateTreeActivateAbilityTaskInstanceData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
};
