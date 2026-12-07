#pragma once

#include "CoreMinimal.h"
#include "Player/FPSFrontendPlayerController.h"   // AFPSFrontendPlayerController: base class
#include "UObject/SoftObjectPtr.h"                // TSoftObjectPtr
#include "FPSMenuPlayerController.generated.h"

class UFPSSessionSubsystem;
class UWorld;

/** Main menu: Create Party / Join Party (with the list of parties found). */
UCLASS()
class FPSGAME_API AFPSMenuPlayerController : public AFPSFrontendPlayerController
{
	GENERATED_BODY()

protected:
	virtual void DrawFrontend() override;

	UPROPERTY(EditDefaultsOnly, Category = "Party")
	TSoftObjectPtr<UWorld> LobbyLevel;

	UPROPERTY(EditDefaultsOnly, Category = "Party", meta = (ClampMin = "1", ClampMax = "16"))
	int32 MaxPartySize = 4;

private:
	UFPSSessionSubsystem* GetSessionSubsystem() const;

	bool bShowJoinList = false;
};
