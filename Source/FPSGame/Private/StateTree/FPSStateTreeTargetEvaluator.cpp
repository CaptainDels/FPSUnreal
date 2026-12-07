#include "StateTree/FPSStateTreeTargetEvaluator.h"

#include "AI/FPSAIController.h"            // AFPSAIController::GetTargetActor, IsTargetVisible
#include "GameFramework/Actor.h"           // AActor
#include "GameFramework/Pawn.h"            // APawn
#include "StateTreeExecutionContext.h"     // FStateTreeExecutionContext::GetInstanceData

void FFPSStateTreeTargetEvaluator::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);

	const AFPSAIController* Controller = Cast<AFPSAIController>(Data.AIController.Get());
	const APawn* MyPawn = Controller ? Controller->GetPawn() : nullptr;
	AActor* Target = Controller ? Controller->GetTargetActor() : nullptr;

	Data.TargetActor      = Target;
	Data.bHasTarget       = Target != nullptr;
	Data.bTargetVisible   = Target && Controller->IsTargetVisible();
	Data.DistanceToTarget = (Target && MyPawn) ? FVector::Dist(MyPawn->GetActorLocation(), Target->GetActorLocation()) : 0.f;
	Data.AttackRange           = Controller ? Controller->GetAttackRange() : 0.f;
	Data.ChaseAcceptableRadius = FMath::Max(Data.AttackRange - Data.ChaseStopMargin, 0.f);
	Data.bInAttackRange        = Data.bTargetVisible && Data.DistanceToTarget <= Data.AttackRange;
}
