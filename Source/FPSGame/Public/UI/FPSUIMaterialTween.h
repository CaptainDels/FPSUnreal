#pragma once

#include "CoreMinimal.h"
#include "CoreGlobals.h"                           // GStartTime
#include "Misc/App.h"                              // FApp::GetCurrentTime
#include "Blueprint/WidgetLayoutLibrary.h"         // UWidgetLayoutLibrary::GetViewportSize / GetViewportScale
#include "Materials/MaterialInstanceDynamic.h"     // UMaterialInstanceDynamic::SetScalarParameterValue

class UObject;

namespace FPSUI
{
	/** The clock of a UI material's Time node: Slate passes app time since start (FGameTime "world" time).
	 *  Events sent to UI materials are stamped with it so the material can animate them. */
	inline float GetMaterialTime()
	{
		return static_cast<float>(FApp::GetCurrentTime() - GStartTime);
	}

	/** Spread as a fraction of half the screen width → radius in widget units (the reticle covers the viewport). */
	inline float SpreadRatioToRadius(const UObject* WorldContext, float SpreadScreenRatio)
	{
		const float ViewportScale = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(WorldContext), UE_KINDA_SMALL_NUMBER);
		const float HalfWidth = UWidgetLayoutLibrary::GetViewportSize(WorldContext).X * 0.5f / ViewportScale;
		return FMath::Max(SpreadScreenRatio, 0.f) * HalfWidth;
	}

	// Parameter names shared by M_UI_CrossHairCross and M_UI_HitMarker.
	inline const FName ImageSizeParam(TEXT("ImageSize"));
	inline const FName TickLengthParam(TEXT("TickLength"));
	inline const FName TickThicknessParam(TEXT("TickThickness"));
	inline const FName GapFromParam(TEXT("GapFrom"));
	inline const FName GapToParam(TEXT("GapTo"));
	inline const FName GapChangeTimeParam(TEXT("GapChangeTime"));
	inline const FName GapBlendTimeParam(TEXT("GapBlendTime"));
}

/** Gap tween played entirely by the UI material (Time node + MF_UI_EaseCurves). C++ only sends "from, to, when":
 *  no curve here, the material owns it. A new target starts from the previous target. */
struct FFPSUIGapTween
{
	float From = 0.f;
	float To = 0.f;
	float StartTime = -1000.f;

	/** New target: the material eases from the previous target to this one, starting now. False if unchanged. */
	bool Retarget(float NewTarget, float Now)
	{
		if (FMath::IsNearlyEqual(NewTarget, To, 0.05f))
			return false;   // under a tenth of a unit: not worth a parameter update
		From = To;
		To = NewTarget;
		StartTime = Now;
		return true;
	}

	/** Snaps to a value with no tween running (initial state). */
	void Reset(float Value)
	{
		From = Value;
		To = Value;
		StartTime = -1000.f;
	}

	void Push(UMaterialInstanceDynamic& Material) const
	{
		Material.SetScalarParameterValue(FPSUI::GapFromParam, From);
		Material.SetScalarParameterValue(FPSUI::GapToParam, To);
		Material.SetScalarParameterValue(FPSUI::GapChangeTimeParam, StartTime);
	}
};
