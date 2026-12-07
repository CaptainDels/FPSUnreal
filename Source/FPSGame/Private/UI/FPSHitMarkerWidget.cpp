#include "UI/FPSHitMarkerWidget.h"

#include "Components/Image.h"                      // UImage::GetDynamicMaterial
#include "Layout/Geometry.h"                       // FGeometry
#include "Materials/MaterialInstanceDynamic.h"     // UMaterialInstanceDynamic

void UFPSHitMarkerWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);   // never eats clicks

	HitMarkerMaterial = HitMarkerImage ? HitMarkerImage->GetDynamicMaterial() : nullptr;
	if (HitMarkerMaterial)
		HitMarkerMaterial->SetScalarParameterValue(IntensityParameter, 0.f);   // hidden until the first hit
}

void UFPSHitMarkerWidget::SetLastHit(const FFPSHitMarkerEvent& HitEvent)
{
	if (HitEvent.Serial == 0 || !HitMarkerMaterial)
		return;   // the binding's initial value: nothing happened yet

	// A kill marker still fading is not downgraded by a plain hit; a new kill always restarts.
	const bool bKill = HitEvent.bKill || (bShowingKill && TimeLeft > 0.f);
	bShowingKill = bKill;
	BaseScale = bKill ? KillScale : 1.f;
	Duration = bKill ? KillDuration : HitDuration;
	TimeLeft = Duration;

	HitMarkerMaterial->SetVectorParameterValue(ColorParameter, bKill ? KillColor : HitColor);
}

void UFPSHitMarkerWidget::SetSpreadScreenRatio(float InSpreadScreenRatio)
{
	SpreadScreenRatio = FMath::Max(InSpreadScreenRatio, 0.f);   // applied in NativeTick (needs the widget size)
}

void UFPSHitMarkerWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// Track the spread even while hidden, so a new marker opens at the right gap.
	DisplayedSpreadRatio = GapInterpSpeed > 0.f
		? FMath::FInterpTo(DisplayedSpreadRatio, SpreadScreenRatio, InDeltaTime, GapInterpSpeed)
		: SpreadScreenRatio;
	if (!HitMarkerImage || !HitMarkerMaterial || TimeLeft <= 0.f)
		return;
	TimeLeft = FMath::Max(TimeLeft - InDeltaTime, 0.f);
	const float Alpha = Duration > 0.f ? TimeLeft / Duration : 0.f;   // 1 → 0 over the marker's life
	// Same conversion as the crosshair: ratio of half the screen width → radius in widget units.
	const float HalfWidth = MyGeometry.GetLocalSize().X * 0.5f;
	const float GapRadius = FMath::Max(DisplayedSpreadRatio * HalfWidth, MinGapRadius);
	// Punch (fast settle: Alpha²) and kill size grow the lines only: the gap stays the spread.
	const float Scale = BaseScale * FMath::Lerp(1.f, PunchScale, Alpha * Alpha);
	const float Length = TickLength * Scale;
	const float Thickness = TickThickness * Scale;
	// Image just big enough for gap + lines + margin; the material works in 0..1 UVs of it.
	const float ImageSize = 2.f * (GapRadius + Length + ImagePadding);
	HitMarkerImage->SetDesiredSizeOverride(FVector2D(ImageSize, ImageSize));
	HitMarkerMaterial->SetScalarParameterValue(IntensityParameter, Alpha);
	HitMarkerMaterial->SetScalarParameterValue(GapSizeParameter, 2.f * GapRadius / ImageSize);
	HitMarkerMaterial->SetScalarParameterValue(TickLengthParameter, Length / ImageSize);
	HitMarkerMaterial->SetScalarParameterValue(TickThicknessParameter, Thickness / ImageSize);
	HitMarkerMaterial->SetScalarParameterValue(EdgeSoftnessParameter, 1.f / ImageSize);   // ~1 px anti-aliasing at any size
}
