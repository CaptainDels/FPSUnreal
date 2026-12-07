#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"   // APlayerController: base class
#include "FPSFrontendPlayerController.generated.h"

/** Base of the menu/lobby controllers: mouse cursor on, draws its ImGui screen every frame (owning machine only). */
UCLASS(Abstract)
class FPSGAME_API AFPSFrontendPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void PlayerTick(float DeltaTime) override;

protected:
	virtual void BeginPlay() override;

	/** Called once per frame inside a valid ImGui context. */
	virtual void DrawFrontend() {}
	
	/** UI size at 1080p (1 = ImGui's native pixel size). Everything scales with the screen height on top of this. */
	UPROPERTY(EditDefaultsOnly, Category = "Frontend", meta = (ClampMin = "0.5", ClampMax = "4"))
	float UIScale = 1.6f;
	/** Current scale: UIScale × (screen height / 1080). Multiply every hard-coded size by it. */
	float GetUIScale() const;
};
