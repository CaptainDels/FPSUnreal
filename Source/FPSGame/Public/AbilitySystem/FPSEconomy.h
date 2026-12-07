#pragma once

#include "CoreMinimal.h"

class UAbilitySystemComponent;
class UWorld;

/** ETF rules in one place. Grants and spending are server-only; reads work everywhere. */
namespace FPSEconomy
{
	/** Current ETF (0 if the ASC has no economy set). */
	FPSGAME_API float GetETF(const UAbilitySystemComponent* ASC);

	/** Server: + BaseAmount × the player's ETFGainMultiplier. */
	FPSGAME_API void GrantETF(UAbilitySystemComponent* ASC, float BaseAmount);

	/** Server: every player of the match gets BaseAmount (each with their own multiplier).
 *  bLivingOnly: skip dead players (Status.Dead, or no pawn while waiting to respawn). */
	FPSGAME_API void GrantETFToTeam(const UWorld* World, float BaseAmount, bool bLivingOnly);
	
	/** Server: takes Cost if the player can afford it. False = nothing taken. */
	FPSGAME_API bool TrySpendETF(UAbilitySystemComponent* ASC, float Cost);
	
	/** Server: + Amount exactly, without the gain multiplier (winnings, refunds: not "earned" ETF). */
	FPSGAME_API void AddETFRaw(UAbilitySystemComponent* ASC, float Amount);
}
