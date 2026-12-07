#pragma once

#include "CoreMinimal.h"
#include "Data/FPSRunUpgradeDefinition.h"   // UFPSRunUpgradeDefinition: base class
#include "FPSItemDefinition.generated.h"

/** A run upgrade that changes the character: stats (StatEffects) and abilities such as procs (AbilitySet).
 *  Its own class so pickups, drop tables and the HUD can tell items from weapon modifiers. */
UCLASS(BlueprintType, Const)
class FPSGAME_API UFPSItemDefinition : public UFPSRunUpgradeDefinition
{
	GENERATED_BODY()
};
