#include "StateTree/FPSStateTreeTask_ActivateAbility.h"

#include "AbilitySystemComponent.h"        // TryActivateAbilitiesByTag
#include "AbilitySystemGlobals.h"          // UAbilitySystemGlobals::GetAbilitySystemComponentFromActor
#include "AIController.h"                  // AAIController::GetPawn
#include "GameFramework/Pawn.h"            // APawn
#include "StateTreeExecutionContext.h"     // FStateTreeExecutionContext::GetInstanceData

namespace
{
	bool TryActivateAbilities(const FFPSStateTreeActivateAbilityTaskInstanceData& Data)
	{
		const APawn* Pawn = Data.AIController ? Data.AIController->GetPawn() : nullptr;
		UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn);
		return ASC && !Data.AbilityTags.IsEmpty() && ASC->TryActivateAbilitiesByTag(Data.AbilityTags);
	}
}

EStateTreeRunStatus FFPSStateTreeTask_ActivateAbility::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	const FInstanceDataType& Data = Context.GetInstanceData(*this);
	const bool bActivated = TryActivateAbilities(Data);

	if (Data.bRepeat)
		return EStateTreeRunStatus::Running;   // keeps going in Tick until the state is left
	return bActivated ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Failed;
}

EStateTreeRunStatus FFPSStateTreeTask_ActivateAbility::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	const FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (!Data.bRepeat)
		return EStateTreeRunStatus::Succeeded;

	TryActivateAbilities(Data);   // fails silently while on cooldown: that IS the fire rate
	return EStateTreeRunStatus::Running;
}
