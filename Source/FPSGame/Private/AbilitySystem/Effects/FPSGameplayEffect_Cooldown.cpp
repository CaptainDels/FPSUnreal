#include "AbilitySystem/Effects/FPSGameplayEffect_Cooldown.h"

#include "Helpers/FPSGameplayTags.h"   // TAG_SetByCaller_Cooldown

UFPSGameplayEffect_Cooldown::UFPSGameplayEffect_Cooldown()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;

	FSetByCallerFloat SetByCallerDuration;
	SetByCallerDuration.DataTag = TAG_SetByCaller_Cooldown;
	DurationMagnitude = FGameplayEffectModifierMagnitude(SetByCallerDuration);
}
