#include "Component/FPSSpawnDirectorComponent.h"

#include "AI/Navigation/NavigationTypes.h"     // FNavLocation
#include "Character/FPSCharacterBase.h"        // AFPSCharacterBase::IsDead
#include "Character/FPSEnemyCharacter.h"       // AFPSEnemyCharacter::SetEnemyDefinition, GetFPSAbilitySystemComponent
#include "Component/FPSAbilitySystemComponent.h"   // ApplyGameplayEffectToSelf (elite effects)
#include "Components/CapsuleComponent.h"       // UCapsuleComponent::GetScaledCapsuleHalfHeight
#include "Data/FPSEnemyDefinition.h"           // UFPSEnemyDefinition::EnemyClass, SpawnCost, SpawnHeightOffset
#include "Engine/World.h"                      // UWorld::SpawnActorDeferred, GetGameState
#include "GameFramework/Actor.h"               // AActor
#include "GameFramework/GameStateBase.h"       // AGameStateBase::PlayerArray
#include "GameFramework/Pawn.h"                // APawn
#include "GameFramework/PlayerState.h"         // APlayerState::GetPawn
#include "AbilitySystem/FPSEconomy.h"          // FPSEconomy::GrantETFToTeam (kill reward)
#include "GameplayEffect.h"                    // UGameplayEffect (CDO)
#include "NavigationSystem.h"                  // UNavigationSystemV1
#include "TimerManager.h"                      // FTimerManager

UFPSSpawnDirectorComponent::UFPSSpawnDirectorComponent()
{
	PrimaryComponentTick.bCanEverTick = false;   // a 0.5 s timer is plenty
	SetIsReplicatedByDefault(false);              // server-only bookkeeping
}

void UFPSSpawnDirectorComponent::BeginPlay()
{
	Super::BeginPlay();

	const AActor* DirectorOwner = GetOwner();
	if (!DirectorOwner || !DirectorOwner->HasAuthority())
		return;   // the GameMode only exists on the server anyway; this guards other owners

	Credits = StartingCredits;
	ElapsedTime = 0.f;
	TimeUntilNextWave = 0.f;   // first wave as soon as the director starts
	if (bStartEnabled)
		SetDirectorEnabled(true);
}

void UFPSSpawnDirectorComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	bEncounterActive = false;
	SetDirectorEnabled(false);
	Super::EndPlay(EndPlayReason);
}

void UFPSSpawnDirectorComponent::SetDirectorEnabled(bool bEnabled)
{
	UWorld* World = GetWorld();
	if (!World || bDirectorEnabled == bEnabled)
		return;

	bDirectorEnabled = bEnabled;
	if (bEnabled)
	{
		const float FirstDelay = HasBegunPlay() && ElapsedTime > 0.f ? DirectorTickInterval : FMath::Max(StartDelay, DirectorTickInterval);
		World->GetTimerManager().SetTimer(DirectorTimerHandle, this, &UFPSSpawnDirectorComponent::TickDirector,
			DirectorTickInterval, /*bLoop=*/true, FirstDelay);
	}
	else
	{
		World->GetTimerManager().ClearTimer(DirectorTimerHandle);
	}
}

// ---------- Encounters (combat rooms) ----------

void UFPSSpawnDirectorComponent::StartEncounter(const FFPSEncounterSettings& Settings, bool bElite, float BudgetMultiplier,
	const TArray<AActor*>& SpawnPoints)
{
	UWorld* World = GetWorld();
	if (!World || !GetOwner() || !GetOwner()->HasAuthority())
		return;

	SetDirectorEnabled(false);   // endless mode off: the room owns the pacing now

	TArray<APawn*> LivingPlayers;
	GetLivingPlayers(LivingPlayers);
	const float PlayerFactor = 1.f + CreditsPerExtraPlayer * static_cast<float>(FMath::Max(LivingPlayers.Num() - 1, 0));

	ActiveEncounter = Settings;
	bEncounterActive = true;
	bEncounterElite = bElite;
	Credits = Settings.Budget * FMath::Max(BudgetMultiplier, 0.f) * GetDifficulty() * PlayerFactor;
	TimeUntilNextWave = Settings.StartDelay;

	EncounterSpawnPoints.Reset();
	for (AActor* Point : SpawnPoints)
	{
		if (Point)
			EncounterSpawnPoints.Add(Point);
	}

	bDirectorEnabled = true;
	World->GetTimerManager().SetTimer(DirectorTimerHandle, this, &UFPSSpawnDirectorComponent::TickDirector,
		DirectorTickInterval, /*bLoop=*/true);
}

void UFPSSpawnDirectorComponent::StopEncounter(bool bDestroyRemaining)
{
	if (!bEncounterActive)
		return;
	bEncounterActive = false;
	bEncounterElite = false;
	Credits = 0.f;
	EncounterSpawnPoints.Reset();
	SetDirectorEnabled(false);

	if (bDestroyRemaining)
	{
		for (const TWeakObjectPtr<AFPSEnemyCharacter>& Enemy : SpawnedEnemies)
		{
			if (Enemy.IsValid())
				Enemy->Destroy();
		}
		SpawnedEnemies.Reset();
	}
}

void UFPSSpawnDirectorComponent::FinishEncounter()
{
	StopEncounter(/*bDestroyRemaining=*/false);   // nobody is left anyway
	OnEncounterCleared.Broadcast();
}

const TArray<FFPSSpawnCard>& UFPSSpawnDirectorComponent::GetActiveCards() const
{
	return (bEncounterActive && !ActiveEncounter.SpawnCards.IsEmpty()) ? ActiveEncounter.SpawnCards : SpawnCards;
}

int32 UFPSSpawnDirectorComponent::GetMaxAliveEnemies() const
{
	return bEncounterActive ? ActiveEncounter.MaxAliveEnemies : MaxAliveEnemies;
}

bool UFPSSpawnDirectorComponent::FindEncounterSpawnPoint(FVector& OutCenter) const
{
	const UNavigationSystemV1* NavSystem = UNavigationSystemV1::GetCurrent(GetWorld());
	TArray<const AActor*, TInlineAllocator<8>> ValidPoints;
	for (const TWeakObjectPtr<AActor>& Point : EncounterSpawnPoints)
	{
		if (Point.IsValid())
			ValidPoints.Add(Point.Get());
	}
	if (!NavSystem || ValidPoints.IsEmpty())
		return false;

	const AActor* Point = ValidPoints[FMath::RandHelper(ValidPoints.Num())];
	FNavLocation NavLocation;
	// Generous vertical extent: the level designer places the point at eye level, the navmesh is on the floor.
	if (!NavSystem->ProjectPointToNavigation(Point->GetActorLocation(), NavLocation, FVector(200.f, 200.f, 500.f)))
		return false;
	OutCenter = NavLocation.Location;
	return true;
}

void UFPSSpawnDirectorComponent::ApplyEliteEffects(AFPSEnemyCharacter& Enemy) const
{
	UFPSAbilitySystemComponent* ASC = Enemy.GetFPSAbilitySystemComponent();
	if (!ASC)
		return;
	for (const TSubclassOf<UGameplayEffect>& EffectClass : EliteEffects)
	{
		if (EffectClass)
			ASC->ApplyGameplayEffectToSelf(EffectClass->GetDefaultObject<UGameplayEffect>(), 1.f, ASC->MakeEffectContext());
	}
}

// ---------- Shared ----------

float UFPSSpawnDirectorComponent::GetDifficulty() const
{
	return 1.f + (ElapsedTime / 60.f) * DifficultyPerMinute;
}

int32 UFPSSpawnDirectorComponent::GetAliveEnemyCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AFPSEnemyCharacter>& Enemy : SpawnedEnemies)
	{
		if (Enemy.IsValid() && !Enemy->IsDead())
			++Count;
	}
	return Count;
}

void UFPSSpawnDirectorComponent::GetLivingPlayers(TArray<APawn*>& OutPlayers) const
{
	OutPlayers.Reset();
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!GameState)
		return;

	for (const APlayerState* PlayerState : GameState->PlayerArray)
	{
		APawn* PlayerPawn = PlayerState ? PlayerState->GetPawn() : nullptr;
		const AFPSCharacterBase* Fighter = Cast<AFPSCharacterBase>(PlayerPawn);
		if (Fighter && !Fighter->IsDead())
			OutPlayers.Add(PlayerPawn);
	}
}

void UFPSSpawnDirectorComponent::TickDirector()
{
	// Forget enemies that were destroyed or are dying. A dying one was KILLED: the whole team is paid, once
	// (an enemy only destroyed — debug skip, room left — is invalid here, not dead, and pays nothing).
	SpawnedEnemies.RemoveAll([this](const TWeakObjectPtr<AFPSEnemyCharacter>& Enemy)
	{
		if (!Enemy.IsValid())
			return true;
		if (!Enemy->IsDead())
			return false;
		if (const UFPSEnemyDefinition* Definition = Enemy->GetEnemyDefinition())
			FPSEconomy::GrantETFToTeam(GetWorld(), Definition->ETFReward, /*bLivingOnly=*/true);   // the dead earn nothing
		return true;
	});
	
	// Encounter cleared: nothing left to buy and nobody standing.
	if (bEncounterActive && !PickCard() && GetAliveEnemyCount() == 0)
	{
		FinishEncounter();
		return;
	}

	TArray<APawn*> LivingPlayers;
	GetLivingPlayers(LivingPlayers);
	if (LivingPlayers.IsEmpty())
		return;   // everyone dead or not spawned yet: no income, no waves, the clock waits

	ElapsedTime += DirectorTickInterval;

	if (!bEncounterActive)
	{
		// Endless income. An encounter only spends the budget it was given.
		const float PlayerFactor = 1.f + CreditsPerExtraPlayer * static_cast<float>(LivingPlayers.Num() - 1);
		Credits = FMath::Min(Credits + BaseCreditsPerSecond * GetDifficulty() * PlayerFactor * DirectorTickInterval, MaxBankedCredits);
	}

	TimeUntilNextWave -= DirectorTickInterval;
	if (TimeUntilNextWave > 0.f)
		return;

	TrySpawnWave(LivingPlayers);
	const float MinInterval = bEncounterActive ? ActiveEncounter.MinWaveInterval : MinWaveInterval;
	const float MaxInterval = bEncounterActive ? ActiveEncounter.MaxWaveInterval : MaxWaveInterval;
	TimeUntilNextWave = FMath::FRandRange(MinInterval, FMath::Max(MinInterval, MaxInterval));
}

const FFPSSpawnCard* UFPSSpawnDirectorComponent::PickCard() const
{
	const float Difficulty = GetDifficulty();
	const TArray<FFPSSpawnCard>& Cards = GetActiveCards();
	const auto IsAvailable = [this, Difficulty](const FFPSSpawnCard& Card)
	{
		return Card.Enemy && Card.Enemy->EnemyClass && Card.Weight > 0.f
			&& Card.MinDifficulty <= Difficulty && Card.Enemy->SpawnCost <= Credits;
	};

	// Weighted random among the cards allowed now and affordable now.
	float TotalWeight = 0.f;
	for (const FFPSSpawnCard& Card : Cards)
	{
		if (IsAvailable(Card))
			TotalWeight += Card.Weight;
	}
	if (TotalWeight <= 0.f)
		return nullptr;   // nothing affordable: save up (endless) or done buying (encounter)

	float Roll = FMath::FRandRange(0.f, TotalWeight);
	for (const FFPSSpawnCard& Card : Cards)
	{
		if (!IsAvailable(Card))
			continue;
		Roll -= Card.Weight;
		if (Roll <= 0.f)
			return &Card;
	}
	return nullptr;
}

bool UFPSSpawnDirectorComponent::FindWaveCenter(const APawn& Anchor, FVector& OutCenter) const
{
	const UNavigationSystemV1* NavSystem = UNavigationSystemV1::GetCurrent(GetWorld());
	if (!NavSystem)
		return false;

	const FVector AnchorLocation = Anchor.GetActorLocation();
	for (int32 Attempt = 0; Attempt < PlacementAttempts; ++Attempt)
	{
		// Reachable = connected to the player's navmesh island: walkers can actually get to them.
		FNavLocation Candidate;
		if (!NavSystem->GetRandomReachablePointInRadius(AnchorLocation, MaxSpawnDistance, Candidate))
			continue;

		if (FVector::Dist2D(Candidate.Location, AnchorLocation) >= MinSpawnDistance)
		{
			OutCenter = Candidate.Location;
			return true;
		}
	}
	return false;   // e.g. the player is in the air far above the navmesh: try again next wave
}

AFPSEnemyCharacter* UFPSSpawnDirectorComponent::SpawnEnemy(const UFPSEnemyDefinition& Definition, const FVector& NavLocation, const APawn& Anchor)
{
	UWorld* World = GetWorld();
	const AFPSEnemyCharacter* EnemyDefaults = Definition.EnemyClass ? Definition.EnemyClass.GetDefaultObject() : nullptr;
	if (!World || !EnemyDefaults)
		return nullptr;

	// Navmesh points are on the floor: lift the capsule so its bottom touches it, plus the flyer offset.
	const float HalfHeight = EnemyDefaults->GetCapsuleComponent() ? EnemyDefaults->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
	const FVector SpawnLocation = NavLocation + FVector(0.f, 0.f, HalfHeight + Definition.SpawnHeightOffset);
	const FRotator FacePlayer(0.f, (Anchor.GetActorLocation() - SpawnLocation).Rotation().Yaw, 0.f);
	const FTransform SpawnTransform(FacePlayer, SpawnLocation);

	// Deferred: the definition must be set before BeginPlay (stats, abilities) and possession (brain, attack range).
	AFPSEnemyCharacter* Enemy = World->SpawnActorDeferred<AFPSEnemyCharacter>(Definition.EnemyClass, SpawnTransform,
		/*Owner=*/nullptr, /*Instigator=*/nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding);
	if (!Enemy)
		return nullptr;

	Enemy->SetEnemyDefinition(&Definition);
	Enemy->FinishSpawning(SpawnTransform);

	if (!IsValid(Enemy))
		return nullptr;   // blocked spot: FinishSpawning destroyed it, and nothing is charged

	// After FinishSpawning: BeginPlay has applied its init stats, the elite effects stack on top.
	if (bEncounterActive && bEncounterElite)
		ApplyEliteEffects(*Enemy);

	SpawnedEnemies.Add(Enemy);
	return Enemy;
}

void UFPSSpawnDirectorComponent::TrySpawnWave(const TArray<APawn*>& LivingPlayers)
{
	const int32 MaxAlive = GetMaxAliveEnemies();
	if (GetAliveEnemyCount() >= MaxAlive)
		return;

	const FFPSSpawnCard* Card = PickCard();
	if (!Card)
		return;

	// Pressure is spread over the team: each wave hunts near a random living player
	// (or appears at one of the room's spawn points, still facing that player).
	const APawn* Anchor = LivingPlayers[FMath::RandHelper(LivingPlayers.Num())];
	if (!Anchor)
		return;
	FVector WaveCenter;
	const bool bFoundCenter = !EncounterSpawnPoints.IsEmpty()
		? FindEncounterSpawnPoint(WaveCenter)
		: FindWaveCenter(*Anchor, WaveCenter);
	if (!bFoundCenter)
		return;

	const UFPSEnemyDefinition& Definition = *Card->Enemy;
	const float Cost = FMath::Max(Definition.SpawnCost, 1.f);
	const UNavigationSystemV1* NavSystem = UNavigationSystemV1::GetCurrent(GetWorld());

	int32 Alive = GetAliveEnemyCount();
	for (int32 Index = 0; Index < MaxWaveSize && Credits >= Cost && Alive < MaxAlive; ++Index)
	{
		// Members gather around the center (first one exactly on it).
		FVector MemberLocation = WaveCenter;
		FNavLocation Spread;
		if (Index > 0 && NavSystem && NavSystem->GetRandomReachablePointInRadius(WaveCenter, WaveSpreadRadius, Spread))
			MemberLocation = Spread.Location;

		if (SpawnEnemy(Definition, MemberLocation, *Anchor))
		{
			Credits -= Cost;
			++Alive;
		}
	}
}
