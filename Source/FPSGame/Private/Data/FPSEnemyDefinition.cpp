#include "Data/FPSEnemyDefinition.h"

const FFPSAttackSpec* UFPSEnemyDefinition::FindAttack(const FGameplayTag& Slot) const
{
	for (const FFPSEnemyAttack& Attack : Attacks)
	{
		if (Attack.Slot.MatchesTagExact(Slot))
			return &Attack.Spec;
	}
	return nullptr;
}
