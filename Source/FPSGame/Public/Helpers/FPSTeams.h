#pragma once

#include "CoreMinimal.h"
#include "GenericTeamAgentInterface.h"   

class AActor;

namespace FPSTeams
{
	inline const FGenericTeamId Players(0);
	inline const FGenericTeamId Enemies(1);

	/** Same team and not the same actor. NoTeam is nobody's ally. You are not your own "ally" (self-damage stays possible). */
	FPSGAME_API bool AreAllies(const AActor* A, const AActor* B);
}
