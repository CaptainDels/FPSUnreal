#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"            // FTimerHandle: by-value member
#include "Game/FPSFrontendGameMode.h"      // AFPSFrontendGameMode: base class
#include "UObject/SoftObjectPtr.h"         // TSoftObjectPtr
#include "FPSLobbyGameMode.generated.h"

class AController;
class APlayerController;
class UFPSClassDefinition;
class UWorld;

/** Party lobby (listen server): players pick a class; once everyone has one, the party travels to GameLevel. */
UCLASS()
class FPSGAME_API AFPSLobbyGameMode : public AFPSFrontendGameMode
{
	GENERATED_BODY()

public:
	AFPSLobbyGameMode();

	/** Server: a lobby controller asked for this class. Validated against its SelectableClasses. */
	void SelectClass(APlayerController* Player, const UFPSClassDefinition* ClassDefinition);

	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;

protected:
	/** Where the party goes once everyone is ready. */
	UPROPERTY(EditDefaultsOnly, Category = "Lobby")
	TSoftObjectPtr<UWorld> GameLevel;

	/** Grace period after the last pick (a join or a leave during it re-evaluates). 0 = instant. */
	UPROPERTY(EditDefaultsOnly, Category = "Lobby", meta = (ClampMin = "0", Units = "s"))
	float StartDelay = 2.f;

private:
	bool IsEveryoneReady() const;
	void UpdateStartCountdown();
	void StartGame();

	FTimerHandle StartTimerHandle;
	bool bTravelling = false;
};
