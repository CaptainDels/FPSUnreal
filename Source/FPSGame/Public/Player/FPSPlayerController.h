#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Templates/SubclassOf.h"
#include "FPSPlayerController.generated.h"

class AFPSPlayerCharacter;
class AFPSRoomEvent;
class AFPSShopTerminal;
class UFPSAbilitySystemComponent;
class UFPSAugmentChoiceComponent;
class UFPSCameraRecoilComponent;
class UFPSCrosshairViewModel;
class UFPSHitMarkerViewModel;
class UFPSInputConfig;
class UFPSReticleWidget;
class UFPSRunUpgradeDefinition;
class UFPSShopComponent;
class UGameplayEffect;
class UInputAction;
class UInputMappingContext;
struct FGameplayEventData;
struct FGameplayTag;
struct FInputActionValue;

UCLASS()
class FPSGAME_API AFPSPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AFPSPlayerController();

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PlayerTick(float DeltaTime) override;

	UFPSCameraRecoilComponent* GetCameraRecoil() const { return CameraRecoil; }

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void PostProcessInput(const float DeltaTime, const bool bGamePaused) override;

private:
	// =====================================================================
	//  Input
	// =====================================================================

	void Look(const FInputActionValue& InputActionValue);
	void Move(const FInputActionValue& InputActionValue);
	void Input_AbilityInputTagPressed(FGameplayTag InputTag);
	void Input_AbilityInputTagReleased(FGameplayTag InputTag);

	UPROPERTY(EditDefaultsOnly, Category = "Inputs")
	TObjectPtr<UInputMappingContext> FPSGameMappingContext;

	UPROPERTY(EditDefaultsOnly, Category = "Inputs")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, Category = "Inputs")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, Category = "Inputs")
	TObjectPtr<const UFPSInputConfig> InputConfig;

	// =====================================================================
	//  HUD (crosshair, hit marker, camera recoil)
	// =====================================================================

	/** Model side: the next shot's spread projected with the camera FOV, as a fraction of half the screen width. */
	float ComputeSpreadScreenRatio() const;

	/** The reticle Widget Blueprint (child of FPSReticleWidget, with "Crosshair" and "HitMarker" children). */
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UFPSReticleWidget> ReticleWidgetClass;

	UPROPERTY(Transient)
	TObjectPtr<UFPSReticleWidget> ReticleWidget;

	UPROPERTY(Transient)
	TObjectPtr<UFPSCrosshairViewModel> CrosshairViewModel;

	UPROPERTY(Transient)
	TObjectPtr<UFPSHitMarkerViewModel> HitMarkerViewModel;

	/** View punch + recovery (local player only). Updated in PlayerTick, after the look input. */
	UPROPERTY(VisibleAnywhere, Category = "Recoil")
	TObjectPtr<UFPSCameraRecoilComponent> CameraRecoil;

	// =====================================================================
	//  Hit markers (server → owning client)
	// =====================================================================

	/** Server: Event.Hit / Event.Kill on this player's ASC. */
	void OnServerCombatEvent(FGameplayTag EventTag, const FGameplayEventData* Payload);

	/** Server: sends what accumulated this frame (one RPC per frame at most). */
	void FlushHitMarkers();

	/** Server → owning client: confirmed hits from one server frame, and whether someone died. */
	UFUNCTION(Client, Unreliable)
	void Client_NotifyHits(uint8 HitCount, bool bKill);

	FDelegateHandle CombatEventHandle;
	int32 PendingHitCount = 0;
	bool bPendingKill = false;
	bool bHitMarkerFlushScheduled = false;

	// =====================================================================
	//  Rooms
	// =====================================================================

	/** Local controller: a room became visible on this machine. */
	void HandleRoomShown(int32 Serial);

	/** Owning client → server: this machine shows room Serial (the run director waits for every player). */
	UFUNCTION(Server, Reliable)
	void Server_ReportRoomShown(int32 Serial);

	FDelegateHandle RoomShownHandle;

	// =====================================================================
	//  Interaction windows (augment choice, shop, room events)
	// =====================================================================

	/** Local: cursor + UI input while a UI window needs the mouse, game input otherwise. */
	void UpdateUICursor();

	/** The local player's augment choice (on their PlayerState). */
	UFPSAugmentChoiceComponent* GetAugmentChoice() const;

	/** Local: offers are waiting for this player's pick. */
	bool IsAugmentChoicePending() const;

	/** The local player's shop (on their PlayerState). */
	UFPSShopComponent* GetShop() const;

	/** Local: the shop terminal the local pawn stands at, or null. */
	const AFPSShopTerminal* FindNearbyShop() const;

	/** Local: the shop window is showing (stock, at a terminal, not closed by the player). */
	bool IsShopWindowOpen() const;

	/** Local: the active room event the local pawn stands at, or null. */
	AFPSRoomEvent* FindNearbyEvent() const;

	/** Local: the event window is showing (at an event, not closed by the player). */
	bool IsEventWindowOpen() const;

	/** Owning client → server: an action on a room event (bet, offering…). The event validates it. */
	UFUNCTION(Server, Reliable)
	void Server_RoomEventAction(AFPSRoomEvent* Event, int32 Action, int32 Value);

	/** The cursor / input mode is currently switched for a UI window. */
	bool bUICursorActive = false;

	/** The player closed the shop window: stays closed until they walk away from the terminal. */
	bool bShopDismissed = false;

	/** The player closed the event window: stays closed until they walk away. */
	bool bEventDismissed = false;

	// =====================================================================
	//  Helpers
	// =====================================================================

	UFPSAbilitySystemComponent* GetFPSAbilitySystemComponent() const;
	AFPSPlayerCharacter* GetFPSPlayerCharacter() const;

	// =====================================================================
	//  Debug: server RPCs (bodies compiled out of shipping builds)
	// =====================================================================

	UFUNCTION(Server, Reliable)
	void Server_DebugAddUpgrade(const UFPSRunUpgradeDefinition* Upgrade);

	UFUNCTION(Server, Reliable)
	void Server_DebugRemoveUpgrade(const UFPSRunUpgradeDefinition* Upgrade);

	UFUNCTION(Server, Reliable)
	void Server_DebugApplyEffect(TSubclassOf<UGameplayEffect> EffectClass);

	UFUNCTION(Server, Reliable)
	void Server_DebugRemoveEffect(TSubclassOf<UGameplayEffect> EffectClass);

	UFUNCTION(Server, Reliable)
	void Server_DebugDamageSelf(float Damage);

	UFUNCTION(Server, Reliable)
	void Server_DebugGiveETF(float Amount);

	UFUNCTION(Server, Reliable)
	void Server_DebugCompleteRoom();

	UFUNCTION(Server, Reliable)
	void Server_DebugSkipRewards();

	UFUNCTION(Server, Reliable)
	void Server_DebugNextRoom();

	UFUNCTION(Server, Reliable)
	void Server_DebugChooseExit(int32 ExitIndex);

	UFUNCTION(Server, Reliable)
	void Server_DebugRerollOffers();

	// =====================================================================
	//  Debug: configuration (controller Blueprint)
	// =====================================================================

	/** Effects the Cheat panel can apply / remove. Also the server-side whitelist. */
	UPROPERTY(EditDefaultsOnly, Category = "Debug")
	TArray<TSubclassOf<UGameplayEffect>> DebugEffects;

	/** GE_Damage, used by the panel's "Damage self" button. */
	UPROPERTY(EditDefaultsOnly, Category = "Debug")
	TSubclassOf<UGameplayEffect> DebugDamageEffect;

	/** Upgrades (weapon modifiers + items) the panel can add/remove. Also the server-side whitelist. */
	UPROPERTY(EditDefaultsOnly, Category = "Debug")
	TArray<TObjectPtr<const UFPSRunUpgradeDefinition>> DebugUpgrades;

	// =====================================================================
	//  Debug: ImGui windows (local player only)
	// =====================================================================
#if !UE_BUILD_SHIPPING && !defined(IMGUI_DISABLE)
	/** One debug section = one panel; each receives this player's ASC. */
	using FDebugSectionFn = void (AFPSPlayerController::*)(UFPSAbilitySystemComponent&);

	/** Visibility test of a panel that only shows in some situations. */
	using FDebugVisibilityFn = bool (AFPSPlayerController::*)() const;

	void RegisterDebugPanels();
	void DrawDebugSection(FDebugSectionFn DrawSection);

	/** Local: the door vote window has something to show (Exit phase, at least one door leads somewhere). */
	bool IsRoomVoteOpen() const;

	// fps.Debug.Class
	void DrawDebugActorInfo(UFPSAbilitySystemComponent& ASC);
	void DrawDebugAttributes(UFPSAbilitySystemComponent& ASC);
	void DrawDebugOwnedTags(UFPSAbilitySystemComponent& ASC);
	void DrawDebugAbilities(UFPSAbilitySystemComponent& ASC);
	void DrawDebugWeapon(UFPSAbilitySystemComponent& ASC);
	void DrawDebugActiveEffects(UFPSAbilitySystemComponent& ASC);

	// fps.Debug.Anim
	void DrawDebugArmsAnimation(UFPSAbilitySystemComponent& ASC);

	// fps.Debug.Cheat
	void DrawDebugUpgrades(UFPSAbilitySystemComponent& ASC);
	void DrawDebugEffectCheats(UFPSAbilitySystemComponent& ASC);
	void DrawDebugDamage(UFPSAbilitySystemComponent& ASC);
	void DrawDebugRoomCheats(UFPSAbilitySystemComponent& ASC);

	// fps.Debug.Room
	void DrawDebugRunInfo(UFPSAbilitySystemComponent& ASC);
	void DrawDebugOtherFighters(UFPSAbilitySystemComponent& ASC);

	// fps.Debug.HUD (the status window reuses DrawDebugOwnedTags / DrawDebugActiveEffects)
	void DrawDebugHudAmmo(UFPSAbilitySystemComponent& ASC);
	void DrawDebugHudVitals(UFPSAbilitySystemComponent& ASC);

	// fps.Debug.Augments / Vote / Shop / Event
	void DrawDebugAugmentChoice(UFPSAbilitySystemComponent& ASC);
	void DrawDebugRoomVote(UFPSAbilitySystemComponent& ASC);
	void DrawDebugShop(UFPSAbilitySystemComponent& ASC);
	void DrawDebugRoomEvent(UFPSAbilitySystemComponent& ASC);

	float DebugDamageAmount = 50.f;
#endif
};
