#include "UI/FPSCrosshairWidget.h"

#include "Components/Image.h"                        // UImage::GetDynamicMaterial, SetDesiredSizeOverride
#include "Materials/MaterialInstanceDynamic.h"       // UMaterialInstanceDynamic::SetScalarParameterValue

void UFPSCrosshairWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);   // drawn on top, never eats clicks

	CrosshairMaterial = CrosshairImage ? CrosshairImage->GetDynamicMaterial() : nullptr;
	if (!CrosshairImage || !CrosshairMaterial)
		return;

	// Fixed square image: the material works in its pixels; nothing is resized at runtime.
	CrosshairImage->SetDesiredSizeOverride(FVector2D(ImageSize, ImageSize));

	// Static look, sent once.
	CrosshairMaterial->SetScalarParameterValue(FPSUI::ImageSizeParam, ImageSize);
	CrosshairMaterial->SetScalarParameterValue(FPSUI::TickLengthParam, TickLength);
	CrosshairMaterial->SetScalarParameterValue(FPSUI::TickThicknessParam, TickThickness);
	CrosshairMaterial->SetScalarParameterValue(FPSUI::GapBlendTimeParam, GapBlendTime);

	// Start closed at the minimum gap, no tween running.
	GapTween.Reset(MinGapRadius);
	GapTween.Push(*CrosshairMaterial);
}

void UFPSCrosshairWidget::SetSpreadScreenRatio(float InSpreadScreenRatio)
{
	if (!CrosshairMaterial)
		return;

	// Target gap in widget units, kept inside the fixed image.
	const float MaxGapRadius = FMath::Max(ImageSize * 0.5f - TickLength - ImagePadding, MinGapRadius);
	const float Target = FMath::Clamp(FPSUI::SpreadRatioToRadius(this, InSpreadScreenRatio), MinGapRadius, MaxGapRadius);

	// The material eases to the target with its own clock and curve; C++ only says from / to / when.
	if (GapTween.Retarget(Target, FPSUI::GetMaterialTime()))
		GapTween.Push(*CrosshairMaterial);
}

void UFPSCrosshairWidget::SetCrosshairOpacity(float InOpacity)
{
	SetRenderOpacity(FMath::Clamp(InOpacity, 0.f, 1.f));   // aiming fades the whole cross
}
