#include "Game/FPSFrontendGameMode.h"

#include "Player/FPSMenuPlayerController.h"   // AFPSMenuPlayerController

AFPSFrontendGameMode::AFPSFrontendGameMode()
{
	DefaultPawnClass = nullptr;
	PlayerControllerClass = AFPSMenuPlayerController::StaticClass();
}
