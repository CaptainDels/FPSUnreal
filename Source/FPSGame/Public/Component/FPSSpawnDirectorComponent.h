#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"   // UActorComponent: base class
#include "Engine/EngineTypes.h"          // EEndPlayReason
#include "Engine/TimerHandle.h"          // FTimerHandle: by-value member
#include "Templates/SubclassOf.h"        // TSubclassOf

#include "FPSSpawnDirectorComponent.generated.h"

class AActor;
class AFPSEnemyCharacter;
class APawn;
class UFPSEnemyDefinition;
class UGameplayEffect;

DECLARE_MULTICAST_DELEGATE(FFPSOnEncounterCleared);

/** One enemy type the director may buy. Its price is the definition's SpawnCost. */
USTRUCT()
struct FPSGAME_API FFPSSpawnCard
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Spawn")
	TObjectPtr<const UFPSEnemyDefinition> Enemy;

	/** Relative chance among the cards the director can afford right now. */
	UPROPERTY(EditAnywhere, Category = "Spawn", meta = (ClampMin = "0"))
	float Weight = 1.f;

	/** Not bought before the difficulty reaches this (keeps tough enemies for later in the run). */
	UPROPERTY(EditAnywhere, Category = "Spawn", meta = (ClampMin = "1"))
	float MinDifficulty = 1.f;
};

/** A room's fight: a fixed budget spent in waves, no income. Cleared = nothing affordable left and every enemy dead. */
USTRUCT()
struct FPSGAME_API FFPSEncounterSettings
{
	GENERATED_BODY()

	/** Credits for the whole fight, × run difficulty × player count (same factors as the endless income). */
	UPROPERTY(EditAnywhere, Category = "Encounter", meta = (ClampMin = "1"))
	float Budget = 120.f;

	/** What this room may spawn. Empty = the director's SpawnCards. */
	UPROPERTY(EditAnywhere, Category = "Encounter", meta = (TitleProperty = "Enemy"))
	TArray<FFPSSpawnCard> SpawnCards;

	/** Breathing time before the first wave. */
	UPROPERTY(EditAnywhere, Category = "Encounter", meta = (ClampMin = "0", Units = "s"))
	float StartDelay = 1.5f;

	UPROPERTY(EditAnywhere, Category = "Encounter", meta = (ClampMin = "0.5", Units = "s"))
	float MinWaveInterval = 2.f;

	UPROPERTY(EditAnywhere, Category = "Encounter", meta = (ClampMin = "0.5", Units = "s"))
	float MaxWaveInterval = 5.f;

	UPROPERTY(EditAnywhere, Category = "Encounter", meta = (ClampMin = "1"))
	int32 MaxAliveEnemies = 12;
};

/** Server-only enemy spawner. Two modes:
 *  - Endless: earns credits (faster as difficulty and player count rise) and spends them in waves.
 *  - Encounter (a combat room): spends a fixed budget, then reports the room cleared.
 *  Waves are one enemy type, grouped on the navmesh near a random living player (or around the room's spawn points). */
UCLASS(ClassGroup = (FPS), meta = (BlueprintSpawnableComponent))
class FPSGAME_API UFPSSpawnDirectorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSSpawnDirectorComponent();

	/** Endless mode on/off (e.g. LVL_Test). Rooms use StartEncounter instead. */
	void SetDirectorEnabled(bool bEnabled);
	bool IsDirectorEnabled() const { return bDirectorEnabled; }

	/** Server: a room's fight. Elite: budget × BudgetMultiplier (the caller's) and EliteEffects on every enemy.
	 *  SpawnPoints: waves appear around them (projected on the navmesh); empty = near a living player. */
	void StartEncounter(const FFPSEncounterSettings& Settings, bool bElite, float BudgetMultiplier, const TArray<AActor*>& SpawnPoints);

	/** Server: ends the encounter WITHOUT the cleared event. bDestroyRemaining removes what is still standing (debug skip). */
	void StopEncounter(bool bDestroyRemaining);

	bool IsEncounterActive() const { return bEncounterActive; }

	/** Server: the encounter's budget is spent and its last enemy died. */
	FFPSOnEncounterCleared OnEncounterCleared;

	float GetCredits() const { return Credits; }
	/** 1 at the start, + DifficultyPerMinute every minute. */
	float GetDifficulty() const;
	int32 GetAliveEnemyCount() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditAnywhere, Category = "Director")
	bool bStartEnabled = true;

	/** Quiet time at the start of the level before the first income tick (endless mode). */
	UPROPERTY(EditAnywhere, Category = "Director", meta = (ClampMin = "0", Units = "s"))
	float StartDelay = 3.f;

	/** What can spawn (endless mode, and encounters that don't list their own). */
	UPROPERTY(EditAnywhere, Category = "Director", meta = (TitleProperty = "Enemy"))
	TArray<FFPSSpawnCard> SpawnCards;

	/** Applied to every enemy of an elite encounter, in order (e.g. GE_Elite: MaxHealth × 1.5 + Status.Elite tag,
	 *  then GE_EliteRefill: Health = MaxHealth, since raising MaxHealth doesn't raise Health). */
	UPROPERTY(EditAnywhere, Category = "Director|Elite")
	TArray<TSubclassOf<UGameplayEffect>> EliteEffects;

	// ---------- Credits ----------
	UPROPERTY(EditAnywhere, Category = "Director|Credits", meta = (ClampMin = "0"))
	float StartingCredits = 30.f;

	/** Income at difficulty 1 with one player. */
	UPROPERTY(EditAnywhere, Category = "Director|Credits", meta = (ClampMin = "0"))
	float BaseCreditsPerSecond = 2.f;

	/** Difficulty = 1 + minutes elapsed × this. Income and encounter budgets are multiplied by the difficulty. */
	UPROPERTY(EditAnywhere, Category = "Director|Credits", meta = (ClampMin = "0"))
	float DifficultyPerMinute = 0.3f;

	/** Extra income / budget per living player beyond the first (0.5 = +50 % each). */
	UPROPERTY(EditAnywhere, Category = "Director|Credits", meta = (ClampMin = "0"))
	float CreditsPerExtraPlayer = 0.5f;

	/** Savings cap, so a long pause at MaxAliveEnemies doesn't turn into one gigantic wave. */
	UPROPERTY(EditAnywhere, Category = "Director|Credits", meta = (ClampMin = "0"))
	float MaxBankedCredits = 400.f;

	// ---------- Waves (endless mode) ----------
	UPROPERTY(EditAnywhere, Category = "Director|Waves", meta = (ClampMin = "0.5", Units = "s"))
	float MinWaveInterval = 4.f;

	UPROPERTY(EditAnywhere, Category = "Director|Waves", meta = (ClampMin = "0.5", Units = "s"))
	float MaxWaveInterval = 10.f;

	UPROPERTY(EditAnywhere, Category = "Director|Waves", meta = (ClampMin = "1"))
	int32 MaxWaveSize = 6;

	/** No spawning while this many enemies are alive (performance + readability). */
	UPROPERTY(EditAnywhere, Category = "Director|Waves", meta = (ClampMin = "1"))
	int32 MaxAliveEnemies = 40;

	// ---------- Placement ----------
	/** Wave centers are at least this far (horizontally) from the chosen player... */
	UPROPERTY(EditAnywhere, Category = "Director|Placement", meta = (ClampMin = "0", Units = "cm"))
	float MinSpawnDistance = 1500.f;

	/** ...and at most this far (navmesh points reachable from the player). */
	UPROPERTY(EditAnywhere, Category = "Director|Placement", meta = (ClampMin = "0", Units = "cm"))
	float MaxSpawnDistance = 3500.f;

	/** Members of a wave spawn within this radius of its center. */
	UPROPERTY(EditAnywhere, Category = "Director|Placement", meta = (ClampMin = "0", Units = "cm"))
	float WaveSpreadRadius = 500.f;

	/** Random points tried before giving up on a wave this time. */
	UPROPERTY(EditAnywhere, Category = "Director|Placement", meta = (ClampMin = "1"))
	int32 PlacementAttempts = 10;

private:
	void TickDirector();
	void TrySpawnWave(const TArray<APawn*>& LivingPlayers);
	void GetLivingPlayers(TArray<APawn*>& OutPlayers) const;
	const FFPSSpawnCard* PickCard() const;
	bool FindWaveCenter(const APawn& Anchor, FVector& OutCenter) const;
	AFPSEnemyCharacter* SpawnEnemy(const UFPSEnemyDefinition& Definition, const FVector& NavLocation, const APawn& Anchor);

	/** Encounter cards if it lists its own, else SpawnCards. */
	const TArray<FFPSSpawnCard>& GetActiveCards() const;
	int32 GetMaxAliveEnemies() const;

	/** A random encounter spawn point, projected on the navmesh. */
	bool FindEncounterSpawnPoint(FVector& OutCenter) const;
	void ApplyEliteEffects(AFPSEnemyCharacter& Enemy) const;

	/** Budget spent and nobody standing: stop, then tell the room. */
	void FinishEncounter();

	static constexpr float DirectorTickInterval = 0.5f;

	bool bDirectorEnabled = false;
	float Credits = 0.f;
	float ElapsedTime = 0.f;       // counts only while someone is alive
	float TimeUntilNextWave = 0.f;
	FTimerHandle DirectorTimerHandle;

	bool bEncounterActive = false;
	bool bEncounterElite = false;

	UPROPERTY(Transient)
	FFPSEncounterSettings ActiveEncounter;

	TArray<TWeakObjectPtr<AActor>> EncounterSpawnPoints;

	/** What we spawned and is still around (pruned every tick). */
	TArray<TWeakObjectPtr<AFPSEnemyCharacter>> SpawnedEnemies;
};
