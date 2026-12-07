#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"   // UGameplayEffect: base class
#include "FPSGameplayEffect_Cooldown.generated.h"

/** The one cooldown effect used by every UFPSGameplayAbility.
 *  Duration comes from SetByCaller.Cooldown; the granted tag is added per ability on the spec. */
UCLASS()
class FPSGAME_API UFPSGameplayEffect_Cooldown : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UFPSGameplayEffect_Cooldown();
};
