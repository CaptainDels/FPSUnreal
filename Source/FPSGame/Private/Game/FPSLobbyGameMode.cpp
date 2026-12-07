#include "Game/FPSLobbyGameMode.h"

#include "Engine/World.h"                       // UWorld::ServerTravel
#include "GameFramework/GameStateBase.h"        // AGameStateBase::PlayerArray
#include "Player/FPSLobbyPlayerController.h"    // AFPSLobbyPlayerController::GetSelectableClasses
#include "Player/FPSPlayerState.h"              // AFPSPlayerState::SetSelectedClass
#include "TimerManager.h"                       // FTimerManager

AFPSLobbyGameMode::AFPSLobbyGameMode()
{
	PlayerControllerClass = AFPSLobbyPlayerController::StaticClass();
	PlayerStateClass = AFPSPlayerState::StaticClass();
	bUseSeamlessTravel = true;   // keeps the PlayerStates (and their picks) through ServerTravel
}

void AFPSLobbyGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	GetWorldTimerManager().SetTimerForNextTick(this, &AFPSLobbyGameMode::UpdateStartCountdown);   // newcomer has no class yet
}

void AFPSLobbyGameMode::Logout(AController* Exiting)
{
	Super::Logout(Exiting);
	// Next tick: the leaver's PlayerState is out of PlayerArray by then.
	GetWorldTimerManager().SetTimerForNextTick(this, &AFPSLobbyGameMode::UpdateStartCountdown);
}

void AFPSLobbyGameMode::SelectClass(APlayerController* Player, const UFPSClassDefinition* ClassDefinition)
{
	const AFPSLobbyPlayerController* LobbyController = Cast<AFPSLobbyPlayerController>(Player);
	AFPSPlayerState* FPSPlayerState = Player ? Player->GetPlayerState<AFPSPlayerState>() : nullptr;
	if (bTravelling || !LobbyController || !FPSPlayerState || !ClassDefinition
		|| !LobbyController->GetSelectableClasses().Contains(ClassDefinition))
		return;   // never trust the client: only classes offered in the lobby

	FPSPlayerState->SetSelectedClass(ClassDefinition);
	UpdateStartCountdown();
}

bool AFPSLobbyGameMode::IsEveryoneReady() const
{
	if (!GameState || GameState->PlayerArray.IsEmpty())
		return false;

	for (const APlayerState* Member : GameState->PlayerArray)
	{
		const AFPSPlayerState* FPSMember = Cast<AFPSPlayerState>(Member);
		if (!FPSMember || !FPSMember->GetSelectedClass())
			return false;
	}
	return true;
}

void AFPSLobbyGameMode::UpdateStartCountdown()
{
	if (bTravelling)
		return;

	FTimerManager& Timers = GetWorldTimerManager();
	if (!IsEveryoneReady())
	{
		Timers.ClearTimer(StartTimerHandle);   // someone joined or unpicked: wait again
		return;
	}

	if (StartDelay <= 0.f)
		StartGame();
	else if (!Timers.IsTimerActive(StartTimerHandle))
		Timers.SetTimer(StartTimerHandle, this, &AFPSLobbyGameMode::StartGame, StartDelay, /*bLoop=*/false);
}

void AFPSLobbyGameMode::StartGame()
{
	if (bTravelling || GameLevel.IsNull() || !IsEveryoneReady())
		return;

	bTravelling = true;
	// Seamless (bUseSeamlessTravel): every client follows; PlayerStates are carried over via CopyProperties.
	GetWorld()->ServerTravel(GameLevel.GetLongPackageName() + TEXT("?listen"));
}
