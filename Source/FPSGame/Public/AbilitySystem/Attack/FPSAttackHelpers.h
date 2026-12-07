#pragma once

#include "CoreMinimal.h"

class UAbilitySystemComponent;
class AActor;
struct FFPSPreparedPayload;
struct FHitResult;

namespace FPSAttack
{
	/** Server: applies the prepared payloads to whatever the hit touched (if it has an ASC), then sends Event.Hit to the source.
	 *  Shared by hitscan (ability) and projectiles (actor), so a hit means the same thing however it was delivered. */
	FPSGAME_API void ApplyPayloadsToHit(UAbilitySystemComponent& SourceASC, const TArray<FFPSPreparedPayload>& Payloads, const FHitResult& Hit);
	
	/** Server: adds a velocity change to a character (knock-up, knockback). Ground targets start falling; flyers stay flying. */
	FPSGAME_API void ApplyKnockback(AActor* Target, const FVector& VelocityChange);
}
