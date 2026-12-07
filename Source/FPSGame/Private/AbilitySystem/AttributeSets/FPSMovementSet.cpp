#include "AbilitySystem/AttributeSets/FPSMovementSet.h"

#include "Net/UnrealNetwork.h"   // DOREPLIFETIME_CONDITION_NOTIFY, FLifetimeProperty

UFPSMovementSet::UFPSMovementSet()
{
	InitWalkSpeed(600.f);
	InitSprintSpeed(800.f);
	InitMoveSpeedMultiplier(1.f);
	InitMaxMoveSpeedMultiplier(3.f);
}

void UFPSMovementSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UFPSMovementSet, WalkSpeed,              COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UFPSMovementSet, SprintSpeed,            COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UFPSMovementSet, MoveSpeedMultiplier,    COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UFPSMovementSet, MaxMoveSpeedMultiplier, COND_None, REPNOTIFY_Always);
}

void UFPSMovementSet::ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const
{
	if (Attribute == GetWalkSpeedAttribute() || Attribute == GetSprintSpeedAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.f);
	}
	else if (Attribute == GetMoveSpeedMultiplierAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxMoveSpeedMultiplier());
	}
	else if (Attribute == GetMaxMoveSpeedMultiplierAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.5f);
	}
}

void UFPSMovementSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UFPSMovementSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UFPSMovementSet::OnRep_WalkSpeed(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFPSMovementSet, WalkSpeed, OldValue);
}

void UFPSMovementSet::OnRep_SprintSpeed(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFPSMovementSet, SprintSpeed, OldValue);
}

void UFPSMovementSet::OnRep_MoveSpeedMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFPSMovementSet, MoveSpeedMultiplier, OldValue);
}

void UFPSMovementSet::OnRep_MaxMoveSpeedMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFPSMovementSet, MaxMoveSpeedMultiplier, OldValue);
}
