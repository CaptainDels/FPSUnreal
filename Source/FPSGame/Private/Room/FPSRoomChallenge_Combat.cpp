#include "Room/FPSRoomChallenge_Combat.h"
#include "Engine/World.h"          // UWorld::GetAuthGameMode
#include "Game/FPSGameMode.h"      // AFPSGameMode::GetSpawnDirector

DEFINE_LOG_CATEGORY_STATIC(LogFPSCombatChallenge, Log, All);

void AFPSRoomChallenge_Combat::OnChallengeStarted(AFPSRoom& Room, bool bElite)
{
	UFPSSpawnDirectorComponent* Director = GetSpawnDirector();
	if (!Director)
	{
		UE_LOG(LogFPSCombatChallenge, Error, TEXT("%s: no spawn director on the GameMode, the room counts as cleared."), *GetName());
		CompleteChallenge();   // never soft-lock the run
		return;
	}

	TArray<AActor*> ValidPoints;
	for (const TObjectPtr<AActor>& Point : SpawnPoints)
	{
		if (Point)
			ValidPoints.Add(Point);
	}

	ClearedHandle = Director->OnEncounterCleared.AddUObject(this, &AFPSRoomChallenge_Combat::HandleEncounterCleared);
	Director->StartEncounter(Encounter, bElite, bElite ? EliteBudgetMultiplier : 1.f, ValidPoints);
}

void AFPSRoomChallenge_Combat::OnChallengeEnded()
{
	if (UFPSSpawnDirectorComponent* Director = GetSpawnDirector())
	{
		Director->OnEncounterCleared.Remove(ClearedHandle);
		if (Director->IsEncounterActive())
			Director->StopEncounter(/*bDestroyRemaining=*/true);   // skipped or unloaded: nothing keeps fighting
	}
	ClearedHandle.Reset();
}

void AFPSRoomChallenge_Combat::HandleEncounterCleared()
{
	CompleteChallenge();
}

UFPSSpawnDirectorComponent* AFPSRoomChallenge_Combat::GetSpawnDirector() const
{
	const UWorld* World = GetWorld();
	const AFPSGameMode* GameMode = World ? World->GetAuthGameMode<AFPSGameMode>() : nullptr;
	return GameMode ? GameMode->GetSpawnDirector() : nullptr;
}
