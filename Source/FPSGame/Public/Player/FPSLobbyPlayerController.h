#pragma once

#include "CoreMinimal.h"
#include "Player/FPSFrontendPlayerController.h"   // AFPSFrontendPlayerController: base class
#include "FPSLobbyPlayerController.generated.h"

class UFPSClassDefinition;

/** Lobby: party list (top right) and class buttons (center). The picks are validated by AFPSLobbyGameMode. */
UCLASS()
class FPSGAME_API AFPSLobbyPlayerController : public AFPSFrontendPlayerController
{
	GENERATED_BODY()

public:
	/** Same on every machine (class defaults): the buttons on clients, the validation list on the server. */
	const TArray<TObjectPtr<const UFPSClassDefinition>>& GetSelectableClasses() const { return SelectableClasses; }

protected:
	virtual void DrawFrontend() override;

	UFUNCTION(Server, Reliable)
	void Server_SelectClass(const UFPSClassDefinition* ClassDefinition);

	/** One button per entry, in this order (Falcon, Gunner, Curser, Amnesiac). */
	UPROPERTY(EditDefaultsOnly, Category = "Lobby")
	TArray<TObjectPtr<const UFPSClassDefinition>> SelectableClasses;

private:
	void DrawPartyWindow();
	void DrawClassPicker();
};
