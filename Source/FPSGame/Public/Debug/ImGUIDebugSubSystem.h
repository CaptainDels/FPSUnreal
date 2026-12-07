#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Engine/EngineBaseTypes.h"
#include "ImGuiDebugSubsystem.generated.h"

class APlayerController;
class FSubsystemCollectionBase;
class UWorld;

enum class EFPSDebugWindow : uint8
{
	Class,          // the local player's ability system (read-only)
	Cheat,          // server-side cheats: upgrades, effects, damage, rooms
	Room,           // run state + every other fighter this machine knows about
	Anim,           // first-person procedural animation (arms AnimInstance)
	HudAmmo,        // fps.Debug.HUD: bottom right, ammo count + magazine line
	HudVitals,      // fps.Debug.HUD: bottom centre, health / shield / energy bars
	HudStatus,      // fps.Debug.HUD: bottom left, owned tags + active effects
	AugmentChoice,  // fps.Debug.Augments: centre, only while the local player has offers to pick from
	RoomVote,       // fps.Debug.Vote: top centre, the doors' offers and votes while the room is done
	Shop,           // fps.Debug.Shop: centre, while the local player stands at a shop terminal
	RoomEvent,      // fps.Debug.Event: centre, while the local player stands at an active room event
	WorldOverlay,   // fps.Debug.EnemyHealth: no window; panels draw in world space on the viewport background, after the camera update
	Count
};

UCLASS()
class FPSGAME_API UImGuiDebugSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	using FDrawPanel = TFunction<void()>;
	/** Optional: the panel is only drawn while this returns true. A window with no visible panel isn't drawn at all. */
	using FShouldDrawPanel = TFunction<bool()>;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override
	{
		RETURN_QUICK_DECLARE_CYCLE_STAT(UImGuiDebugSubsystem, STATGROUP_Tickables);
	}
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override
	{
		return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
	}

	/** Adds a section to a window. Same window + name replaces the old one. */
	void RegisterPanel(EFPSDebugWindow Window, FName PanelName, const UObject* Owner, FDrawPanel Draw,
		FShouldDrawPanel ShouldDraw = nullptr);

	/** Removes every panel this owner registered (call from its EndPlay). */
	void UnregisterPanels(const UObject* Owner);

	/** WorldOverlay panels only: world location → ImGui screen position. False if behind the camera. */
	static bool ProjectWorldToImGui(const APlayerController& Viewer, const FVector& WorldLocation, FVector2D& OutScreenPosition);

private:
	struct FDebugPanel
	{
		EFPSDebugWindow Window;
		FName Name;
		TWeakObjectPtr<const UObject> Owner;   // a dead owner's panels are skipped even if it forgot to unregister
		FDrawPanel Draw;
		FShouldDrawPanel ShouldDraw;           // empty = always

		bool IsVisible() const { return Owner.IsValid() && (!ShouldDraw || ShouldDraw()); }
	};

	void DrawWindow(EFPSDebugWindow Window) const;

	/** Runs after this world's cameras are updated, so world-space drawing matches the frame being rendered. */
	void HandlePostActorTick(UWorld* TickedWorld, ELevelTick TickType, float DeltaSeconds);

	TArray<FDebugPanel> Panels;
	FDelegateHandle PostActorTickHandle;
};
