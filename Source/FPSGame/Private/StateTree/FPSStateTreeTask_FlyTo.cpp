#include "StateTree/FPSStateTreeTask_FlyTo.h"
#include "AIController.h"                 
#include "CollisionQueryParams.h"          
#include "CollisionShape.h"                
#include "Engine/EngineTypes.h"           
#include "Engine/HitResult.h"              
#include "Engine/World.h"                  
#include "GameFramework/Actor.h"           
#include "GameFramework/Pawn.h"           
#include "StateTreeExecutionContext.h"    

EStateTreeRunStatus FFPSStateTreeTask_FlyTo::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	return Steer(Context.GetInstanceData(*this));   // start moving this frame, not next
}

EStateTreeRunStatus FFPSStateTreeTask_FlyTo::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	return Steer(Context.GetInstanceData(*this));
}

EStateTreeRunStatus FFPSStateTreeTask_FlyTo::Steer(const FInstanceDataType& Data)
{
	APawn* Pawn = Data.AIController ? Data.AIController->GetPawn() : nullptr;
	const AActor* Target = Data.TargetActor;
	UWorld* World = Pawn ? Pawn->GetWorld() : nullptr;
	if (!Pawn || !Target || !World)
		return EStateTreeRunStatus::Failed;

	const FVector PawnLocation = Pawn->GetActorLocation();
	const FVector TargetLocation = Target->GetActorLocation();

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(FPSFlyTo), /*bTraceComplex=*/false, Pawn);
	QueryParams.AddIgnoredActor(Target);

	// 1. Hover point: on our side of the target, StandOffDistance away, HoverHeight up.
	FVector Away = PawnLocation - TargetLocation;
	Away.Z = 0.f;
	Away = Away.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	FVector Goal = TargetLocation + Away * Data.StandOffDistance + FVector::UpVector * Data.HoverHeight;

	// 2. Keep the hover point off the floor (slopes, stairs, a target standing on a ledge).
	FHitResult GroundHit;
	if (World->LineTraceSingleByChannel(GroundHit, Goal, Goal - FVector::UpVector * Data.MinGroundClearance, ECC_WorldStatic, QueryParams))
		Goal.Z = GroundHit.ImpactPoint.Z + Data.MinGroundClearance;

	const FVector ToGoal = Goal - PawnLocation;
	const float Distance = ToGoal.Size();
	if (Distance <= Data.AcceptableRadius)
		return Data.bFinishOnArrival ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Running;

	FVector Direction = ToGoal / Distance;

	// 3. Wall ahead: slide along it and lift, instead of pushing into it.
	FHitResult ObstacleHit;
	const float ProbeRadius = Pawn->GetSimpleCollisionRadius();
	if (Data.ObstacleProbeDistance > 0.f
		&& World->SweepSingleByChannel(ObstacleHit, PawnLocation, PawnLocation + Direction * Data.ObstacleProbeDistance,
			FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeSphere(ProbeRadius), QueryParams))
	{
		const FVector Slide = FVector::VectorPlaneProject(Direction, ObstacleHit.ImpactNormal);
		Direction = (Slide + ObstacleHit.ImpactNormal * 0.5f + FVector::UpVector * 0.5f).GetSafeNormal();
	}

	// 4. Ease in near the goal so it settles instead of overshooting and oscillating.
	const float InputScale = FMath::Clamp(Distance / (Data.AcceptableRadius * 4.f), 0.25f, 1.f);
	Pawn->AddMovementInput(Direction, InputScale);

	return EStateTreeRunStatus::Running;
}
