#include "Player/FPSFrontendPlayerController.h"

#ifndef IMGUI_DISABLE
THIRD_PARTY_INCLUDES_START
#include <imgui.h>
THIRD_PARTY_INCLUDES_END
#endif

void AFPSFrontendPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController())
		return;

	// Menus need the mouse; game input stays on so console / ImGui toggles still work.
	SetShowMouseCursor(true);
	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
}

float AFPSFrontendPlayerController::GetUIScale() const
{
#ifndef IMGUI_DISABLE
	const float ScreenHeight = ImGui::GetIO().DisplaySize.y;
	return UIScale * (ScreenHeight > 0.f ? ScreenHeight / 1080.f : 1.f);
#else
	return UIScale;
#endif
}

void AFPSFrontendPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);   // PlayerTick only runs for local controllers
#ifndef IMGUI_DISABLE
	ImGui::FScopedContext ScopedContext;   // this PIE instance's context
	if (!ScopedContext)
		return;

	// Bigger text for every frontend window (title bars included); widget sizes use GetUIScale() themselves.
	ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * GetUIScale());
	DrawFrontend();
	ImGui::PopFont();
#endif
}

