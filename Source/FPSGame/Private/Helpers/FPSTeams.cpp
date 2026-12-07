#include "Helpers/FPSTeams.h"

#include "GameFramework/Actor.h"   // AActor

bool FPSTeams::AreAllies(const AActor* A, const AActor* B)
{
	if (!A || !B || A == B)
		return false;

	const IGenericTeamAgentInterface* TeamAgentA = Cast<IGenericTeamAgentInterface>(A);
	const IGenericTeamAgentInterface* TeamAgentB = Cast<IGenericTeamAgentInterface>(B);
	if (!TeamAgentA || !TeamAgentB)
		return false;

	const FGenericTeamId TeamA = TeamAgentA->GetGenericTeamId();
	return TeamA != FGenericTeamId::NoTeam && TeamA == TeamAgentB->GetGenericTeamId();
}
