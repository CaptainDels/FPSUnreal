#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"   // UUserWidget: base class
#include "FPSReticleWidget.generated.h"

class UFPSCrosshairWidget;
class UFPSHitMarkerWidget;
class UFPSCrosshairViewModel;
class UFPSHitMarkerViewModel;

/** Screen-center HUD: hosts the crosshair and the hit marker and hands each one the viewmodels it displays.
 *  Knows nothing about the game; the player controller creates it and passes the viewmodels once. */
UCLASS(Abstract)
class FPSGAME_API UFPSReticleWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Call once, right after CreateWidget. Children keep their own Manual viewmodel slots and View Bindings. */
	void SetViewModels(UFPSCrosshairViewModel* InCrosshairViewModel, UFPSHitMarkerViewModel* InHitMarkerViewModel);

protected:
	/** Child WBP_Crosshair. Must be named exactly "Crosshair". */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UFPSCrosshairWidget> Crosshair;

	/** Child WBP_HitMarker. Must be named exactly "HitMarker". */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UFPSHitMarkerWidget> HitMarker;
};
