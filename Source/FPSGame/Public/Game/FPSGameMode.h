#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"   // AGameModeBase: base class
#include "FPSGameMode.generated.h"

class AActor;
class APlayerController;
class AController;
class UClass;
class UFPSClassDefinition;
class UFPSLoadoutComponent;
class UFPSRunDirectorComponent;
class UFPSAugmentRewardComponent;
class UFPSSpawnDirectorComponent;

UCLASS()
class FPSGAME_API AFPSGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFPSGameMode();

	/** Runs for every joining player (login and seamless travel), before their pawn is spawned. */
	virtual void GenericPlayerInitialization(AController* NewPlayer) override;

	/** Spawns the pawn of the player's class instead of one fixed DefaultPawnClass. */
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;

	/** Inside a run, (re)spawn at the current room's entrance instead of the hub's Player Start. */
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

	/** The engine reuses a controller's first StartSpot forever; inside a run, always ask ChoosePlayerStart. */
	virtual bool ShouldSpawnAtStartSpot(AController* Player) override;
	
	/** Login spawn waits until the player's machine shows the room they will stand in (run director). */
	virtual bool PlayerCanRestart_Implementation(APlayerController* Player) override;


	UFPSSpawnDirectorComponent* GetSpawnDirector() const { return SpawnDirector; }
	UFPSRunDirectorComponent* GetRunDirector() const { return RunDirector; }
	UFPSAugmentRewardComponent* GetAugmentRewards() const { return AugmentRewards; }


	/** Server: destroys the controller's current pawn, resets the player's run state, spawns a fresh pawn. */
	void RespawnPlayer(AController* Controller);

protected:
	/** Class given to every joining player until a class-selection screen exists. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Classes")
	TObjectPtr<const UFPSClassDefinition> DefaultClassDefinition;

	/** Enemy spawner: configure cards and pacing on BP_FPSGameMode. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS|Enemies")
	TObjectPtr<UFPSSpawnDirectorComponent> SpawnDirector;

	/** Rooms of the run: streaming, travel, (later) floor generation and the room flow. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS|Run")
	TObjectPtr<UFPSRunDirectorComponent> RunDirector;
	
	/** Augment offers after a challenge (rarity weights, offer count). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS|Run")
	TObjectPtr<UFPSAugmentRewardComponent> AugmentRewards;


private:
	UFPSLoadoutComponent* GetLoadoutComponent(const AController* Controller) const;
};
