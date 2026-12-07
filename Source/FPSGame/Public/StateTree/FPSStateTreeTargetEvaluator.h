#pragma once

#include "CoreMinimal.h"
#include "StateTreeEvaluatorBase.h"   // FStateTreeEvaluatorCommonBase: base struct
#include "FPSStateTreeTargetEvaluator.generated.h"

class AActor;
class AAIController;
struct FStateTreeExecutionContext;

USTRUCT()
struct FPSGAME_API FFPSStateTreeTargetEvaluatorInstanceData
{
	GENERATED_BODY()

	/** Bound automatically to the schema's AIController. */
	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AAIController> AIController = nullptr;

	UPROPERTY(EditAnywhere, Category = "Output")
	TObjectPtr<AActor> TargetActor = nullptr;

	UPROPERTY(EditAnywhere, Category = "Output")
	bool bHasTarget = false;

	UPROPERTY(EditAnywhere, Category = "Output")
	bool bTargetVisible = false;

	UPROPERTY(EditAnywhere, Category = "Output")
	float DistanceToTarget = 0.f;
	
	/** Move To stops this much closer than AttackRange, so a chase always ends inside attack range. */
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0"))
	float ChaseStopMargin = 80.f;
	
	/** The enemy's AttackRange (from its definition, via the controller). */
	UPROPERTY(EditAnywhere, Category = "Output")
	float AttackRange = 0.f;
	
	/** AttackRange - ChaseStopMargin: bind it to Move To / Fly To "Acceptable Radius". */
	UPROPERTY(EditAnywhere, Category = "Output")
	float ChaseAcceptableRadius = 0.f;
	
	/** Target visible AND within AttackRange: the one condition for "attack now". */
	UPROPERTY(EditAnywhere, Category = "Output")
	bool bInAttackRange = false;
};

/** Exposes AFPSAIController's target to the tree, for conditions and task bindings. */
USTRUCT(meta = (DisplayName = "FPS Target"))
struct FPSGAME_API FFPSStateTreeTargetEvaluator : public FStateTreeEvaluatorCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FFPSStateTreeTargetEvaluatorInstanceData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual void Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
};
