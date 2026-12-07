#pragma once

#include "CoreMinimal.h"
#include "MVVMViewModelBase.h"   // UMVVMViewModelBase: base class, UE_MVVM_SET_PROPERTY_VALUE
#include "FPSCrosshairViewModel.generated.h"

/** What the crosshair displays. Filled by the player controller, read by the crosshair widget through View Bindings. */
UCLASS(BlueprintType)
class FPSGAME_API UFPSCrosshairViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	float GetSpreadScreenRatio() const { return SpreadScreenRatio; }
	void SetSpreadScreenRatio(float NewValue) { UE_MVVM_SET_PROPERTY_VALUE(SpreadScreenRatio, NewValue); }
	float GetCrosshairOpacity() const { return CrosshairOpacity; }
	void SetCrosshairOpacity(float NewValue) { UE_MVVM_SET_PROPERTY_VALUE(CrosshairOpacity, NewValue); }

private:
	/** Spread circle radius as a fraction of HALF the screen width (0 = perfectly accurate: no circle). */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, Setter, meta = (AllowPrivateAccess = "true"))
	float SpreadScreenRatio = 0.f;
	/** 1 = crosshair fully visible, 0 = hidden (aiming down sights). */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, Setter, meta = (AllowPrivateAccess = "true"))
	float CrosshairOpacity = 1.f;
};
