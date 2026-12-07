#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"   // UUserWidget: base class
#include "UI/FPSUIMaterialTween.h"  // FFPSUIGapTween: by-value member
#include "FPSCrosshairWidget.generated.h"

class UImage;
class UMaterialInstanceDynamic;

/** Crosshair view: a cross drawn by M_UI_CrossHairCross. The gap between its 4 lines = the spread.
 *  All animation is in the material (Time node + MF_UI_EaseCurves): this widget only sends targets and their start time. */
UCLASS(Abstract)
class FPSGAME_API UFPSCrosshairWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** MVVM binding target: FPSCrosshairViewModel.SpreadScreenRatio → this. */
	UFUNCTION(BlueprintCallable, Category = "Crosshair")
	void SetSpreadScreenRatio(float InSpreadScreenRatio);

	/** MVVM binding target: FPSCrosshairViewModel.CrosshairOpacity → this. */
	UFUNCTION(BlueprintCallable, Category = "Crosshair")
	void SetCrosshairOpacity(float InOpacity);

protected:
	virtual void NativeConstruct() override;

	/** The Image using M_UI_CrossHairCross. Must be named exactly "CrosshairImage" in the Widget Blueprint. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> CrosshairImage;

	/** Side of the fixed square image the material draws in (widget units). Big enough for the widest spread. */
	UPROPERTY(EditAnywhere, Category = "Crosshair", meta = (ClampMin = "16"))
	float ImageSize = 512.f;

	/** Line sizes in widget units (pixels at 1080p with default DPI scaling). */
	UPROPERTY(EditAnywhere, Category = "Crosshair", meta = (ClampMin = "1"))
	float TickLength = 8.f;

	UPROPERTY(EditAnywhere, Category = "Crosshair", meta = (ClampMin = "0.5"))
	float TickThickness = 2.f;

	/** The gap never gets smaller than this (a tiny spread stays readable). Keep the hit marker's equal. */
	UPROPERTY(EditAnywhere, Category = "Crosshair", meta = (ClampMin = "0"))
	float MinGapRadius = 6.f;

	/** Margin inside the image so the line ends and the anti-aliasing are not clipped. */
	UPROPERTY(EditAnywhere, Category = "Crosshair", meta = (ClampMin = "0"))
	float ImagePadding = 3.f;

	/** How long the material eases the gap to a new spread (s). 0 = instant. Keep the hit marker's equal. */
	UPROPERTY(EditAnywhere, Category = "Crosshair", meta = (ClampMin = "0", Units = "s"))
	float GapBlendTime = 0.08f;

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CrosshairMaterial;

	FFPSUIGapTween GapTween;
};
