#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"              // UAttributeSet (base), FGameplayAttributeData / FGameplayAttribute, ATTRIBUTE_ACCESSORS_BASIC
#include "AbilitySystemComponent.h"    // required in the header: the macro's inline Set<Attr>() calls UAbilitySystemComponent::SetNumericAttributeBase
#include "FPSMovementSet.generated.h"

class FLifetimeProperty;

/** Movement tuning read by UFPSCharacterMovementComponent. Shared by players and enemies (walk, fly, roll).
 *  Base values come from each class's / enemy's init effect. */
UCLASS()
class FPSGAME_API UFPSMovementSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UFPSMovementSet();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;

	/** Max speed on the ground and in the air (cm/s), before MoveSpeedMultiplier. Replaces the CMC's MaxWalkSpeed. */
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Movement", ReplicatedUsing = OnRep_WalkSpeed)
	FGameplayAttributeData WalkSpeed;
	ATTRIBUTE_ACCESSORS_BASIC(UFPSMovementSet, WalkSpeed)

	/** Max ground speed while sprinting (cm/s), before MoveSpeedMultiplier. */
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Movement", ReplicatedUsing = OnRep_SprintSpeed)
	FGameplayAttributeData SprintSpeed;
	ATTRIBUTE_ACCESSORS_BASIC(UFPSMovementSet, SprintSpeed)

	/** Multiplies the current max speed. 1 = normal, 0.5 = slowed. */
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Movement", ReplicatedUsing = OnRep_MoveSpeedMultiplier)
	FGameplayAttributeData MoveSpeedMultiplier;
	ATTRIBUTE_ACCESSORS_BASIC(UFPSMovementSet, MoveSpeedMultiplier)

	/** Upper bound for MoveSpeedMultiplier, so stacked speed buffs can't break movement. */
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Movement", ReplicatedUsing = OnRep_MaxMoveSpeedMultiplier)
	FGameplayAttributeData MaxMoveSpeedMultiplier;
	ATTRIBUTE_ACCESSORS_BASIC(UFPSMovementSet, MaxMoveSpeedMultiplier)

protected:
	UFUNCTION()
	void OnRep_WalkSpeed(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_SprintSpeed(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_MoveSpeedMultiplier(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_MaxMoveSpeedMultiplier(const FGameplayAttributeData& OldValue);

private:
	void ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const;
};
