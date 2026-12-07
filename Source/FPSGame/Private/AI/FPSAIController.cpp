#include "AI/FPSAIController.h"

#include "AbilitySystem/FPSAbilitySystemRegistry.h"   // UFPSAbilitySystemRegistry::GetAll
#include "AbilitySystemComponent.h"                // HasMatchingGameplayTag, GetAvatarActor
#include "AbilitySystemGlobals.h"                  // UAbilitySystemGlobals::GetAbilitySystemComponentFromActor
#include "Character/FPSEnemyCharacter.h"           // AFPSEnemyCharacter::GetEnemyDefinition
#include "CollisionQueryParams.h"                  // FCollisionQueryParams, SCENE_QUERY_STAT
#include "Component/FPSAbilitySystemComponent.h"   // UFPSAbilitySystemComponent (registry entries)
#include "Components/StateTreeAIComponent.h"       // UStateTreeAIComponent
#include "Data/FPSEnemyDefinition.h"               // UFPSEnemyDefinition::Behavior
#include "Engine/HitResult.h"                      // FHitResult
#include "Engine/World.h"                          // UWorld::LineTraceSingleByChannel, GetSubsystem
#include "GameFramework/Pawn.h"                    // APawn::GetPawnViewLocation
#include "GenericTeamAgentInterface.h"             // IGenericTeamAgentInterface, FGenericTeamId::GetAttitude
#include "Helpers/FPSCollisionChannels.h"          // FPSCollision::Weapon
#include "Helpers/FPSGameplayTags.h"               // TAG_Status_Dead, TAG_Status_Stunned
#include "StateTree.h"                             // UStateTree
#include "TimerManager.h"                          // FTimerManager
#include "UObject/UObjectGlobals.h"                // FObjectInitializer

namespace
{
	/** Anything with an ASC tagged Status.Dead (players, enemies, future turrets) is not a target. */
	bool IsActorDead(const AActor* Actor)
	{
		const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor);
		return ASC && ASC->HasMatchingGameplayTag(TAG_Status_Dead);
	}
}

AFPSAIController::AFPSAIController(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Brain: started by AAIController::OnPossess once the pawn (and its definition) is known.
	StateTreeComponent = CreateDefaultSubobject<UStateTreeAIComponent>(TEXT("StateTree"));
	StateTreeComponent->SetStartLogicAutomatically(false);
	BrainComponent = StateTreeComponent;
	bStartAILogicOnPossess = true;

	RotationBlockedTags.AddTag(TAG_Status_Stunned);
}

void AFPSAIController::OnPossess(APawn* InPawn)
{
	// 1. Team from the pawn (team attitude decides who is prey).
	if (const IGenericTeamAgentInterface* TeamAgent = Cast<IGenericTeamAgentInterface>(InPawn))
		SetGenericTeamId(TeamAgent->GetGenericTeamId());

	// 2. Behavior and attack range from the enemy definition, before Super starts the brain.
	AttackRange = 0.f;
	if (const AFPSEnemyCharacter* Enemy = Cast<AFPSEnemyCharacter>(InPawn))
	{
		if (const UFPSEnemyDefinition* Definition = Enemy->GetEnemyDefinition())
		{
			AttackRange = Definition->AttackRange;
			if (Definition->Behavior)
				StateTreeComponent->SetStateTree(Definition->Behavior);
		}
	}

	Super::OnPossess(InPawn);   // starts the StateTree (bStartAILogicOnPossess)

	UpdateTarget();   // pick the prey immediately: the tree's first tick already has someone to chase
	GetWorldTimerManager().SetTimer(TargetUpdateTimerHandle, this, &AFPSAIController::UpdateTarget, TargetUpdateInterval, /*bLoop=*/true);
}

void AFPSAIController::OnUnPossess()
{
	GetWorldTimerManager().ClearTimer(TargetUpdateTimerHandle);
	ResetTarget();
	Super::OnUnPossess();   // stops the brain (bStopAILogicOnUnposses)
}

void AFPSAIController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(TargetUpdateTimerHandle);
	Super::EndPlay(EndPlayReason);
}

void AFPSAIController::UpdateControlRotation(float DeltaTime, bool bUpdatePawn)
{
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetPawn());
	if (ASC && ASC->HasAnyMatchingGameplayTags(RotationBlockedTags))
		return;   // stunned: keep facing (and aiming) wherever we were when the stun landed
	Super::UpdateControlRotation(DeltaTime, bUpdatePawn);
}

void AFPSAIController::ResetTarget()
{
	TargetActor.Reset();
	bTargetVisible = false;
	ClearFocus(EAIFocusPriority::Gameplay);
}

bool AFPSAIController::IsValidTarget(const AActor* Candidate) const
{
	const APawn* MyPawn = GetPawn();
	return MyPawn && IsValid(Candidate) && !IsActorDead(Candidate)
		&& FGenericTeamId::GetAttitude(MyPawn, Candidate) == ETeamAttitude::Hostile;
}

AActor* AFPSAIController::FindNearestTarget() const
{
	const APawn* MyPawn = GetPawn();
	const UWorld* World = GetWorld();
	const UFPSAbilitySystemRegistry* Registry = World ? World->GetSubsystem<UFPSAbilitySystemRegistry>() : nullptr;
	if (!MyPawn || !Registry)
		return nullptr;

	// Every fighter in the world, seen or not: Risk of Rain monsters always know where you are.
	TArray<UFPSAbilitySystemComponent*> AllASCs;
	Registry->GetAll(AllASCs);

	AActor* BestTarget = nullptr;
	float BestDistanceSq = TNumericLimits<float>::Max();
	for (const UFPSAbilitySystemComponent* CandidateASC : AllASCs)
	{
		AActor* Candidate = CandidateASC ? CandidateASC->GetAvatarActor() : nullptr;   // the body, not the PlayerState
		if (!IsValidTarget(Candidate))
			continue;

		const float DistanceSq = FVector::DistSquared(MyPawn->GetActorLocation(), Candidate->GetActorLocation());
		if (DistanceSq < BestDistanceSq)
		{
			BestTarget = Candidate;
			BestDistanceSq = DistanceSq;
		}
	}
	return BestTarget;
}

bool AFPSAIController::HasLineOfSight(const AActor* Target) const
{
	const APawn* MyPawn = GetPawn();
	UWorld* World = GetWorld();
	if (!MyPawn || !Target || !World)
		return false;

	// Same channel as our shots: "can I see it" == "can I hit it".
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FPSAILineOfSight), /*bTraceComplex=*/false, MyPawn);
	FHitResult Hit;
	const bool bBlocked = World->LineTraceSingleByChannel(Hit, MyPawn->GetPawnViewLocation(), Target->GetActorLocation(),
		FPSCollision::Weapon, Params);
	return !bBlocked || Hit.GetActor() == Target;
}

void AFPSAIController::UpdateTarget()
{
	const APawn* MyPawn = GetPawn();
	if (!MyPawn || IsActorDead(MyPawn))
	{
		// Our body is dying: stop thinking. The body is destroyed after DeathDuration, which unpossesses us.
		GetWorldTimerManager().ClearTimer(TargetUpdateTimerHandle);
		ResetTarget();
		if (BrainComponent)
			BrainComponent->StopLogic(TEXT("Pawn died"));
		return;
	}

	// Sticky prey: keep chasing the same fighter until it dies or leaves, then take the nearest one.
	AActor* Target = TargetActor.Get();
	if (!IsValidTarget(Target))
		Target = FindNearestTarget();

	TargetActor = Target;
	bTargetVisible = Target && HasLineOfSight(Target);

	// Focus drives the control rotation → GetAimRay → where shots go. Only aim at what we can actually hit;
	// otherwise path following faces the movement direction while we chase.
	if (bTargetVisible)
		SetFocus(Target, EAIFocusPriority::Gameplay);
	else
		ClearFocus(EAIFocusPriority::Gameplay);
}
