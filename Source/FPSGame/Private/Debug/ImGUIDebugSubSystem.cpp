#include "Debug/ImGuiDebugSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Subsystems/SubsystemCollection.h"
#include "HAL/IConsoleManager.h"   // TAutoConsoleVariable

#ifndef IMGUI_DISABLE
THIRD_PARTY_INCLUDES_START
#include <imgui.h>
THIRD_PARTY_INCLUDES_END
#endif

namespace
{
	TAutoConsoleVariable<bool> CVarDebugClass(TEXT("fps.Debug.Class"), false,
		TEXT("Show the local player's class debug window (actor info, attributes, tags, abilities, weapon, effects)."));
	TAutoConsoleVariable<bool> CVarDebugCheat(TEXT("fps.Debug.Cheat"), false,
		TEXT("Show the cheat window (upgrades, debug effects, debug damage, rooms)."));
	TAutoConsoleVariable<bool> CVarDebugRoom(TEXT("fps.Debug.Room"), false,
		TEXT("Show the room window (run state, every other fighter this machine knows about)."));
	TAutoConsoleVariable<bool> CVarDebugAnim(TEXT("fps.Debug.Anim"), false,
		TEXT("Show the animation window (first-person arms: inputs, procedural layers, sprint, aim)."));
	TAutoConsoleVariable<bool> CVarDebugHUD(TEXT("fps.Debug.HUD"), false,
		TEXT("Show the debug HUD: ammo (bottom right), health / shield / energy (bottom centre), tags + effects (bottom left)."));
	TAutoConsoleVariable<bool> CVarDebugAugments(TEXT("fps.Debug.Augments"), true,
		TEXT("Show the augment choice window when the local player has offers to pick from (temporary UI: on by default)."));
	TAutoConsoleVariable<bool> CVarDebugVote(TEXT("fps.Debug.Vote"), true,
	TEXT("Show the door vote window (offers, votes, countdown) in the Exit phase (temporary UI: on by default)."));
	TAutoConsoleVariable<bool> CVarDebugShop(TEXT("fps.Debug.Shop"), true,
	TEXT("Show the shop window when the local player stands at a shop terminal (temporary UI: on by default)."));
	TAutoConsoleVariable<bool> CVarDebugEvent(TEXT("fps.Debug.Event"), true,
	TEXT("Show the room event window (gambling…) when the local player stands at one (temporary UI: on by default)."));
	TAutoConsoleVariable<bool> CVarDebugEnemyHealth(TEXT("fps.Debug.EnemyHealth"), true,
	TEXT("Show world-space health bars above damaged enemies (temporary UI: on by default)."));


	
	bool IsWindowEnabled(EFPSDebugWindow Window)
	{
		switch (Window)
		{
		case EFPSDebugWindow::Class:         return CVarDebugClass.GetValueOnGameThread();
		case EFPSDebugWindow::Cheat:         return CVarDebugCheat.GetValueOnGameThread();
		case EFPSDebugWindow::Room:          return CVarDebugRoom.GetValueOnGameThread();
		case EFPSDebugWindow::Anim:          return CVarDebugAnim.GetValueOnGameThread();
		case EFPSDebugWindow::HudAmmo:
		case EFPSDebugWindow::HudVitals:
		case EFPSDebugWindow::HudStatus:     return CVarDebugHUD.GetValueOnGameThread();   // one switch, three windows
		case EFPSDebugWindow::AugmentChoice: return CVarDebugAugments.GetValueOnGameThread();
		case EFPSDebugWindow::RoomVote:      return CVarDebugVote.GetValueOnGameThread();
		case EFPSDebugWindow::Shop:         return CVarDebugShop.GetValueOnGameThread();
		case EFPSDebugWindow::RoomEvent: return CVarDebugEvent.GetValueOnGameThread();
		case EFPSDebugWindow::WorldOverlay:  return CVarDebugEnemyHealth.GetValueOnGameThread();


		default:                             return false;
		}
	}

	const char* GetWindowTitle(EFPSDebugWindow Window)
	{
		switch (Window)
		{
		case EFPSDebugWindow::Class: return "FPS Debug - Class";
		case EFPSDebugWindow::Cheat: return "FPS Debug - Cheat";
		case EFPSDebugWindow::Room: return "FPS Debug - Room";
		case EFPSDebugWindow::Anim: return "FPS Debug - Anim";
		case EFPSDebugWindow::HudAmmo: return "FPS HUD - Ammo";     
		case EFPSDebugWindow::HudVitals: return "FPS HUD - Vitals";
		case EFPSDebugWindow::HudStatus: return "FPS HUD - Status";
		case EFPSDebugWindow::AugmentChoice: return "FPS - Augment Choice";
		case EFPSDebugWindow::RoomVote: return "FPS - Room Vote";
		case EFPSDebugWindow::Shop: return "FPS - Shop";
		case EFPSDebugWindow::RoomEvent: return "FPS - Event";
		default: return "FPS Debug";
		}
	}

	/** Where each free window first appears (side by side, not stacked), and its starting size. */
	ImVec2 GetWindowDefaultPos(EFPSDebugWindow Window)
	{
		return ImVec2(20.f + 470.f * static_cast<float>(Window), 20.f);
	}
	constexpr float DefaultWindowWidth = 450.f;
	constexpr float DefaultWindowHeight = 500.f;

	// ---------- Anchored windows: pinned to the viewport, no title bar, not movable ----------
	bool IsAnchoredWindow(EFPSDebugWindow Window)
	{
		return Window == EFPSDebugWindow::HudAmmo || Window == EFPSDebugWindow::HudVitals
			|| Window == EFPSDebugWindow::HudStatus || Window == EFPSDebugWindow::AugmentChoice
			|| Window == EFPSDebugWindow::RoomVote || Window == EFPSDebugWindow::Shop
			|| Window == EFPSDebugWindow::RoomEvent;
	}

	struct FAnchoredLayout
	{
		ImVec2 Pivot;           // which point of the window sits on the matching point of the viewport
		float Width;            // fixed width (px)
		float MaxHeightRatio;   // of the viewport height; past it the window scrolls
		float BackgroundAlpha;
	};

	FAnchoredLayout GetAnchoredLayout(EFPSDebugWindow Window)
	{
		switch (Window)
		{
		case EFPSDebugWindow::HudAmmo: return { ImVec2(1.f, 1.f),   340.f, 0.30f, 0.55f };   // bottom right
		case EFPSDebugWindow::HudVitals: return { ImVec2(0.5f, 1.f),  440.f, 0.30f, 0.55f };   // bottom centre
		case EFPSDebugWindow::AugmentChoice: return { ImVec2(0.5f, 0.5f), 560.f, 0.70f, 0.90f };   // screen centre
		case EFPSDebugWindow::RoomVote: return { ImVec2(0.5f, 0.f),  460.f, 0.40f, 0.70f };   // top centre
		case EFPSDebugWindow::Shop: return { ImVec2(0.5f, 0.5f), 560.f, 0.70f, 0.90f };
		case EFPSDebugWindow::RoomEvent: return { ImVec2(0.5f, 0.5f), 520.f, 0.70f, 0.90f };
		default: return { ImVec2(0.f, 1.f),   400.f, 0.45f, 0.55f };   // bottom left (tags)
		}
	}
	constexpr float AnchorMargin = 16.f;
}

void UImGuiDebugSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	PostActorTickHandle = FWorldDelegates::OnWorldPostActorTick.AddUObject(this, &UImGuiDebugSubsystem::HandlePostActorTick);
}

void UImGuiDebugSubsystem::Deinitialize()
{
	FWorldDelegates::OnWorldPostActorTick.Remove(PostActorTickHandle);
	Panels.Reset();
	Super::Deinitialize();
}

void UImGuiDebugSubsystem::RegisterPanel(EFPSDebugWindow Window, FName PanelName, const UObject* Owner, FDrawPanel Draw,
	FShouldDrawPanel ShouldDraw)
{
	Panels.RemoveAll([Window, PanelName](const FDebugPanel& Panel) { return Panel.Window == Window && Panel.Name == PanelName; });
	Panels.Add({ Window, PanelName, Owner, MoveTemp(Draw), MoveTemp(ShouldDraw) });
}

void UImGuiDebugSubsystem::UnregisterPanels(const UObject* Owner)
{
	Panels.RemoveAll([Owner](const FDebugPanel& Panel) { return Panel.Owner.Get() == Owner; });
}

void UImGuiDebugSubsystem::Tick(float DeltaTime)
{
#ifndef IMGUI_DISABLE
	if (Panels.IsEmpty())
		return;
	// WorldOverlay isn't a window: HandlePostActorTick draws it, after the camera update.
	bool bAnyWindow = false;
	for (uint8 Index = 0; Index < static_cast<uint8>(EFPSDebugWindow::Count); ++Index)
	{
		const EFPSDebugWindow Window = static_cast<EFPSDebugWindow>(Index);
		bAnyWindow |= Window != EFPSDebugWindow::WorldOverlay && IsWindowEnabled(Window);
	}
	if (!bAnyWindow)
		return;   // no ImGui context work at all while every window is off
	ImGui::FScopedContext ScopedContext;
	if (!ScopedContext)
		return;
	for (uint8 Index = 0; Index < static_cast<uint8>(EFPSDebugWindow::Count); ++Index)
	{
		const EFPSDebugWindow Window = static_cast<EFPSDebugWindow>(Index);
		if (Window != EFPSDebugWindow::WorldOverlay && IsWindowEnabled(Window))
			DrawWindow(Window);
	}
#endif
}

void UImGuiDebugSubsystem::DrawWindow(EFPSDebugWindow Window) const
{
#ifndef IMGUI_DISABLE
	// Only the panels that want to be drawn now; none = no window at all (e.g. no augment to choose).
	TArray<const FDebugPanel*, TInlineAllocator<8>> VisiblePanels;
	for (const FDebugPanel& Panel : Panels)
	{
		if (Panel.Window == Window && Panel.IsVisible())
			VisiblePanels.Add(&Panel);
	}
	if (VisiblePanels.IsEmpty())
		return;

	const bool bAnchored = IsAnchoredWindow(Window);
	ImGuiWindowFlags WindowFlags = ImGuiWindowFlags_None;

	if (bAnchored)
	{
		// Re-anchored every frame (Always): follows viewport resizes, the window can't drift.
		const ImGuiViewport* Viewport = ImGui::GetMainViewport();
		const FAnchoredLayout Layout = GetAnchoredLayout(Window);
		// The viewport point matching the pivot, pulled inward by the margin (pivot 0 → +margin, 1 → -margin, 0.5 → 0).
		const ImVec2 Anchor(
			Viewport->WorkPos.x + Viewport->WorkSize.x * Layout.Pivot.x + AnchorMargin * (1.f - 2.f * Layout.Pivot.x),
			Viewport->WorkPos.y + Viewport->WorkSize.y * Layout.Pivot.y + AnchorMargin * (1.f - 2.f * Layout.Pivot.y));
		ImGui::SetNextWindowPos(Anchor, ImGuiCond_Always, Layout.Pivot);
		ImGui::SetNextWindowSize(ImVec2(Layout.Width, 0.f), ImGuiCond_Always);   // height 0 = auto-fit to the content
		ImGui::SetNextWindowSizeConstraints(ImVec2(Layout.Width, 0.f),
			ImVec2(Layout.Width, Viewport->WorkSize.y * Layout.MaxHeightRatio));
		ImGui::SetNextWindowBgAlpha(Layout.BackgroundAlpha);
		WindowFlags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove
			| ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing
			| ImGuiWindowFlags_NoNav;
	}
	else
	{
		// FirstUseEver: only when ImGui has no saved layout for this window; after that, your own moves/resizes are kept.
		ImGui::SetNextWindowPos(GetWindowDefaultPos(Window), ImGuiCond_FirstUseEver);
		ImGui::SetNextWindowSize(ImVec2(DefaultWindowWidth, DefaultWindowHeight), ImGuiCond_FirstUseEver);
		// Applied every frame, unlike FirstUseEver: even a saved or auto-fitted size can't exceed these bounds.
		ImGui::SetNextWindowSizeConstraints(ImVec2(300.f, 150.f), ImVec2(600.f, MAX_flt));
	}

	if (ImGui::Begin(GetWindowTitle(Window), nullptr, WindowFlags))
	{
		for (const FDebugPanel* Panel : VisiblePanels)
		{
			const FString Label = Panel->Name.ToString();
			ImGui::PushID(TCHAR_TO_UTF8(*Label));
			if (bAnchored)
			{
				// Anchored: always open, a light title line instead of a collapsing header.
				ImGui::SeparatorText(TCHAR_TO_UTF8(*Label));
				Panel->Draw();
			}
			else if (ImGui::CollapsingHeader(TCHAR_TO_UTF8(*Label), ImGuiTreeNodeFlags_DefaultOpen))
			{
				Panel->Draw();
			}
			ImGui::PopID();
		}
	}
	ImGui::End();   // always paired with Begin, even when the window is collapsed
#endif
}

void UImGuiDebugSubsystem::HandlePostActorTick(UWorld* TickedWorld, ELevelTick TickType, float DeltaSeconds)
{
#ifndef IMGUI_DISABLE
	// Every world broadcasts this delegate (each PIE client, the editor world…): only draw for ours.
	if (TickedWorld != GetWorld() || !IsWindowEnabled(EFPSDebugWindow::WorldOverlay))
		return;
	const bool bHasOverlayPanel = Panels.ContainsByPredicate([](const FDebugPanel& Panel)
		{ return Panel.Window == EFPSDebugWindow::WorldOverlay; });
	if (!bHasOverlayPanel)
		return;
	ImGui::FScopedContext ScopedContext;
	if (!ScopedContext)
		return;
	for (const FDebugPanel& Panel : Panels)
	{
		if (Panel.Window == EFPSDebugWindow::WorldOverlay && Panel.IsVisible())
			Panel.Draw();
	}
#endif
}
bool UImGuiDebugSubsystem::ProjectWorldToImGui(const APlayerController& Viewer, const FVector& WorldLocation, FVector2D& OutScreenPosition)
{
#ifndef IMGUI_DISABLE
	FVector2D ViewportPosition;
	if (!Viewer.ProjectWorldLocationToScreen(WorldLocation, ViewportPosition))
		return false;   // behind the camera
	int32 ViewportWidth = 0;
	int32 ViewportHeight = 0;
	Viewer.GetViewportSize(ViewportWidth, ViewportHeight);
	if (ViewportWidth <= 0 || ViewportHeight <= 0)
		return false;
	// ImGui's main viewport is the overlay widget on the game viewport, in desktop coordinates
	// (multi-viewports are on): offset by its position, rescale in case its size differs from the render size.
	const ImGuiViewport* MainViewport = ImGui::GetMainViewport();
	OutScreenPosition.X = MainViewport->Pos.x + ViewportPosition.X * MainViewport->Size.x / ViewportWidth;
	OutScreenPosition.Y = MainViewport->Pos.y + ViewportPosition.Y * MainViewport->Size.y / ViewportHeight;
	return true;
#else
	return false;
#endif
}