#pragma once

#include "CoreMinimal.h"
#include "Tasks/StateTreeAITask.h"   // FStateTreeAIActionTaskBase: base struct
#include "FPSStateTreeTask_FlyTo.generated.h"

class AActor;
class AAIController;
struct FStateTreeExecutionContext;
struct FStateTreeTransitionResult;

USTRUCT()
struct FPSGAME_API FFPSStateTreeFlyToTaskInstanceData
{
	GENERATED_BODY()

	/** Bound automatically to the schema's AIController. */
	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AAIController> AIController = nullptr;

	/** Who to fly around. Bind to FPS Target.TargetActor. */
	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<AActor> TargetActor = nullptr;

	/** Horizontal distance kept from the target. */
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0", Units = "cm"))
	float StandOffDistance = 1200.f;

	/** Height above the target to hover at. */
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (Units = "cm"))
	float HoverHeight = 350.f;

	/** The hover point is never closer than this to the ground below it. */
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0", Units = "cm"))
	float MinGroundClearance = 200.f;

	/** Within this distance of the hover point, stop pushing. */
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "1", Units = "cm"))
	float AcceptableRadius = 150.f;

	/** How far ahead to look for walls. 0 = no avoidance. */
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0", Units = "cm"))
	float ObstacleProbeDistance = 300.f;

	/** Off: keeps station around the target until the state is left. On: succeeds on arrival. */
	UPROPERTY(EditAnywhere, Category = "Parameter")
	bool bFinishOnArrival = false;
};

/** Direct 3D steering for flying bodies (no navmesh): hover near the target, slide along obstacles, keep off the floor. */
USTRUCT(meta = (DisplayName = "FPS Fly To", Category = "AI|Action"))
struct FPSGAME_API FFPSStateTreeTask_FlyTo : public FStateTreeAIActionTaskBase
{
	GENERATED_BODY()

	using FInstanceDataType = FFPSStateTreeFlyToTaskInstanceData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;

private:
	static EStateTreeRunStatus Steer(const FInstanceDataType& Data);
};
