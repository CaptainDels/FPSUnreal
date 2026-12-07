#include "UI/FPSReticleWidget.h"

#include "MVVMBlueprintLibrary.h"        // UMVVMBlueprintLibrary::SetViewModelByClass
#include "UI/FPSCrosshairViewModel.h"    // UFPSCrosshairViewModel (complete type: converted to TScriptInterface)
#include "UI/FPSCrosshairWidget.h"       // UFPSCrosshairWidget (complete type: converted to UUserWidget*)
#include "UI/FPSHitMarkerViewModel.h"    // UFPSHitMarkerViewModel
#include "UI/FPSHitMarkerWidget.h"       // UFPSHitMarkerWidget

void UFPSReticleWidget::SetViewModels(UFPSCrosshairViewModel* InCrosshairViewModel, UFPSHitMarkerViewModel* InHitMarkerViewModel)
{
	// Each child gets exactly the viewmodels it has a slot for (an unknown class would log an MVVM error).
	if (Crosshair && InCrosshairViewModel)
		UMVVMBlueprintLibrary::SetViewModelByClass(Crosshair, InCrosshairViewModel);

	if (HitMarker)
	{
		if (InHitMarkerViewModel)
			UMVVMBlueprintLibrary::SetViewModelByClass(HitMarker, InHitMarkerViewModel);   // events
		if (InCrosshairViewModel)
			UMVVMBlueprintLibrary::SetViewModelByClass(HitMarker, InCrosshairViewModel);   // spread → gap
	}
}
