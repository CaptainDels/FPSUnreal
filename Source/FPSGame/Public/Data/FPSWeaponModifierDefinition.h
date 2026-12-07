#pragma once

#include "CoreMinimal.h"
#include "Data/FPSRunUpgradeDefinition.h"          // UFPSRunUpgradeDefinition: base class
#include "AbilitySystem/Attack/FPSAttackTypes.h"   // FFPSHitPayload: by-value UPROPERTY
#include "FPSWeaponModifierDefinition.generated.h"

class UFPSDeliveryBase;

/** A run upgrade that changes the weapon's attack: extra on-hit effects, and rarely how it shoots.
 *  Stats and abilities come from the base class. */
UCLASS(BlueprintType, Const)
class FPSGAME_API UFPSWeaponModifierDefinition : public UFPSRunUpgradeDefinition
{
	GENERATED_BODY()

public:
	/** Extra on-hit effects added to the weapon's attack. Their Magnitude is multiplied by the stack count. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "On Hit", meta = (TitleProperty = "Effect"))
	TArray<FFPSHitPayload> AddedPayloads;

	/** Optional: replaces how the weapon shoots. Leave empty for most modifiers. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery", Instanced)
	TObjectPtr<UFPSDeliveryBase> DeliveryOverride;

	/** When several modifiers override the delivery, the highest priority wins (ties: the one picked up first). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery")
	int32 DeliveryPriority = 0;
};
