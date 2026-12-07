#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"   // AGameModeBase: base class
#include "FPSFrontendGameMode.generated.h"

class APlayerController;

/** Menu levels: no pawns, the controller draws the screen. */
UCLASS()
class FPSGAME_API AFPSFrontendGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFPSFrontendGameMode();

protected:
	/** Engine default would RestartPlayer (spawn a pawn). Menus have none. */
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override {}
};
