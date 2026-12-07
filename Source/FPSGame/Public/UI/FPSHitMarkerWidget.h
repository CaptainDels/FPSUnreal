#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"       // UUserWidget: base class
#include "UI/FPSHitMarkerViewModel.h"   // FFPSHitMarkerEvent: UFUNCTION parameter
#include "FPSHitMarkerWidget.generated.h"

class UImage;
class UMaterialInstanceDynamic;
struct FGeometry;

/** Hit marker view: a cross drawn by M_UI_HitMarker, whose gap follows the weapon spread.
 *  Inputs only come from viewmodels: LastHit (hit marker VM) and SpreadScreenRatio (crosshair VM). */

UCLASS(Abstract)
class FPSGAME_API UFPSHitMarkerWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** MVVM binding target: FPSHitMarkerViewModel.LastHit → this. */
	UFUNCTION(BlueprintCallable, Category = "Hit Marker")
	void SetLastHit(const FFPSHitMarkerEvent& HitEvent);
	
	/** MVVM binding target: FPSCrosshairViewModel.SpreadScreenRatio → this. The gap between the 4 lines = the spread. */
	UFUNCTION(BlueprintCallable, Category = "Hit Marker")
	void SetSpreadScreenRatio(float InSpreadScreenRatio);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** The Image using M_UI_HitMarker. Must be named exactly "HitMarkerImage". */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> HitMarkerImage;

	UPROPERTY(EditAnywhere, Category = "Hit Marker")
	FLinearColor HitColor = FLinearColor(1.f, 1.f, 1.f, 1.f);

	UPROPERTY(EditAnywhere, Category = "Hit Marker")
	FLinearColor KillColor = FLinearColor(1.f, 0.15f, 0.1f, 1.f);

	UPROPERTY(EditAnywhere, Category = "Hit Marker", meta = (ClampMin = "0.05", Units = "s"))
	float HitDuration = 0.2f;

	UPROPERTY(EditAnywhere, Category = "Hit Marker", meta = (ClampMin = "0.05", Units = "s"))
	float KillDuration = 0.45f;

	/** Size of a kill marker relative to a hit marker. */
	UPROPERTY(EditAnywhere, Category = "Hit Marker", meta = (ClampMin = "0.1"))
	float KillScale = 1.4f;

	/** The marker starts this much bigger and settles to its size ("punch"). */
	UPROPERTY(EditAnywhere, Category = "Hit Marker", meta = (ClampMin = "1"))
	float PunchScale = 1.3f;
	
	/** Line sizes in widget units (pixels at 1080p). Punch and kill scale apply to these, never to the gap. */
	UPROPERTY(EditAnywhere, Category = "Hit Marker", meta = (ClampMin = "1"))
	float TickLength = 10.f;

	UPROPERTY(EditAnywhere, Category = "Hit Marker", meta = (ClampMin = "0.5"))
	float TickThickness = 2.f;

	/** The gap never gets smaller than this (keep it equal to the crosshair's MinRingRadius so both line up). */
	UPROPERTY(EditAnywhere, Category = "Hit Marker", meta = (ClampMin = "0"))
	float MinGapRadius = 8.f;

	/** Margin inside the image so the line ends and the anti-aliasing are not clipped. */
	UPROPERTY(EditAnywhere, Category = "Hit Marker", meta = (ClampMin = "0"))
	float ImagePadding = 3.f;

	/** How fast the gap follows the spread (match the crosshair's RingInterpSpeed). 0 = instant. */
	UPROPERTY(EditAnywhere, Category = "Hit Marker", meta = (ClampMin = "0"))
	float GapInterpSpeed = 18.f;

	UPROPERTY(EditAnywhere, Category = "Hit Marker|Material")
	FName GapSizeParameter = TEXT("GapSize");

	UPROPERTY(EditAnywhere, Category = "Hit Marker|Material")
	FName TickLengthParameter = TEXT("TickLength");

	UPROPERTY(EditAnywhere, Category = "Hit Marker|Material")
	FName TickThicknessParameter = TEXT("TickThickness");

	UPROPERTY(EditAnywhere, Category = "Hit Marker|Material")
	FName EdgeSoftnessParameter = TEXT("EdgeSoftness");
	
	/** Parameter names in M_UI_HitMarker. */
	UPROPERTY(EditAnywhere, Category = "Hit Marker|Material")
	FName IntensityParameter = TEXT("Intensity");

	UPROPERTY(EditAnywhere, Category = "Hit Marker|Material")
	FName ColorParameter = TEXT("Color");

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> HitMarkerMaterial;

	float TimeLeft = 0.f;
	float SpreadScreenRatio = 0.f;
	/** The ratio currently drawn; eases toward SpreadScreenRatio. */
	float DisplayedSpreadRatio = 0.f;
	float Duration = 0.f;
	float BaseScale = 1.f;
	bool bShowingKill = false;
};
