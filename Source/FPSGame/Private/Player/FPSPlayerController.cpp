#include "Player/FPSPlayerController.h"
#include "Abilities/GameplayAbility.h"
#include "Abilities/GameplayAbilityTypes.h"
#include "AbilitySystem/Attack/FPSAttackTypes.h"
#include "AbilitySystem/Attack/FPSDelivery.h"
#include "AbilitySystem/AttributeSets/FPSEconomySet.h"
#include "AbilitySystem/AttributeSets/FPSEnergySet.h"
#include "AbilitySystem/AttributeSets/FPSHealthSet.h"
#include "AbilitySystem/AttributeSets/FPSMovementSet.h"
#include "AbilitySystem/AttributeSets/FPSWeaponSet.h"
#include "AbilitySystem/FPSAbilitySystemRegistry.h"
#include "AbilitySystem/FPSEconomy.h"
#include "AbilitySystemGlobals.h"
#include "ActiveGameplayEffectHandle.h"
#include "Animation/FPSArmAnimInstance.h"
#include "Blueprint/UserWidget.h"
#include "Camera/PlayerCameraManager.h"
#include "Character/FPSPlayerCharacter.h"
#include "Component/FPSAbilitySystemComponent.h"
#include "Component/FPSAugmentChoiceComponent.h"
#include "Component/FPSCameraRecoilComponent.h"
#include "Component/FPSLoadoutComponent.h"
#include "Component/FPSRunDirectorComponent.h"
#include "Component/FPSShopComponent.h"
#include "Component/FPSSpawnDirectorComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Data/FPSClassDefinition.h"
#include "Data/FPSFloorDefinition.h"
#include "Data/FPSRoomDefinition.h"
#include "Data/FPSRunUpgradeDefinition.h"
#include "Data/FPSWeaponDefinition.h"
#include "Data/FPSWeaponModifierDefinition.h"
#include "Debug/ImGUIDebugSubSystem.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/World.h"
#include "Game/FPSGameMode.h"
#include "Game/FPSGameState.h"
#include "GameFramework/PlayerState.h"
#include "GameplayAbilitySpec.h"
#include "GameplayEffect.h"
#include "GameplayEffectTypes.h"
#include "GameplayTagContainer.h"
#include "HAL/IConsoleManager.h"
#include "Helpers/FPSGameplayTags.h"
#include "Input/FPSInputConfig.h"
#include "InputActionValue.h"
#include "Interfaces/FPSCombatInterface.h"
#include "Misc/CString.h"
#include "Player/FPSPlayerState.h"
#include "Room/FPSRoomChallenge.h"
#include "Room/FPSRoomEvent.h"
#include "Room/FPSRoomStreamingSubsystem.h"
#include "Room/FPSRoomTypes.h"
#include "Room/FPSShopTerminal.h"
#include "TimerManager.h"
#include "UI/FPSCrosshairViewModel.h"
#include "UI/FPSHitMarkerViewModel.h"
#include "UI/FPSReticleWidget.h"
#include "UObject/Class.h"

#ifndef IMGUI_DISABLE
THIRD_PARTY_INCLUDES_START
#include <imgui.h>
THIRD_PARTY_INCLUDES_END
#endif

// =====================================================================
//  Lifecycle
// =====================================================================

AFPSPlayerController::AFPSPlayerController()
{
	CameraRecoil = CreateDefaultSubobject<UFPSCameraRecoilComponent>(TEXT("CameraRecoil"));
}

void AFPSPlayerController::BeginPlay()
{
	Super::BeginPlay();

	check(FPSGameMappingContext);
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		Subsystem->AddMappingContext(FPSGameMappingContext, 0);

	if (IsLocalController())
	{
		// Coming from the menus/lobby (GameAndUI + cursor, stored on the viewport): give the mouse back to the game.
		SetShowMouseCursor(false);
		SetInputMode(FInputModeGameOnly());

		// HUD: the viewmodels exist even without a widget (PlayerTick / Client_NotifyHits feed them regardless).
		CrosshairViewModel = NewObject<UFPSCrosshairViewModel>(this);
		HitMarkerViewModel = NewObject<UFPSHitMarkerViewModel>(this);
		if (ReticleWidgetClass)
		{
			ReticleWidget = CreateWidget<UFPSReticleWidget>(this, ReticleWidgetClass);
			if (ReticleWidget)
			{
				ReticleWidget->SetViewModels(CrosshairViewModel, HitMarkerViewModel);
				ReticleWidget->AddToViewport();
			}
		}

		// Rooms: tell the server when this machine can see a new room (it waits for everyone before moving players).
		if (UFPSRoomStreamingSubsystem* RoomStreaming = GetWorld()->GetSubsystem<UFPSRoomStreamingSubsystem>())
		{
			RoomShownHandle = RoomStreaming->OnRoomShown.AddUObject(this, &AFPSPlayerController::HandleRoomShown);
			// The room may already be visible (joined mid-travel, controller recreated): report it now.
			const AFPSGameState* FPSGameState = GetWorld()->GetGameState<AFPSGameState>();
			const int32 CurrentSerial = FPSGameState ? FPSGameState->GetCurrentRoom().Serial : INDEX_NONE;
			if (CurrentSerial != INDEX_NONE && RoomStreaming->IsRoomShown(CurrentSerial))
				HandleRoomShown(CurrentSerial);
		}

#if !UE_BUILD_SHIPPING && !defined(IMGUI_DISABLE)
		RegisterDebugPanels();
#endif
	}

	// Hit marker source (server only): this player's ASC lives on the PlayerState, which already exists here.
	if (HasAuthority())
	{
		if (UFPSAbilitySystemComponent* ASC = GetFPSAbilitySystemComponent())
		{
			FGameplayTagContainer CombatEvents;
			CombatEvents.AddTag(TAG_Event_Hit);
			CombatEvents.AddTag(TAG_Event_Kill);
			CombatEventHandle = ASC->AddGameplayEventTagContainerDelegate(CombatEvents,
				FGameplayEventTagMulticastDelegate::FDelegate::CreateUObject(this, &AFPSPlayerController::OnServerCombatEvent));
		}
	}
}

void AFPSPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (UFPSRoomStreamingSubsystem* RoomStreaming = World->GetSubsystem<UFPSRoomStreamingSubsystem>())
			RoomStreaming->OnRoomShown.Remove(RoomShownHandle);
#if !UE_BUILD_SHIPPING && !defined(IMGUI_DISABLE)
		if (UImGuiDebugSubsystem* Debug = World->GetSubsystem<UImGuiDebugSubsystem>())
			Debug->UnregisterPanels(this);
#endif
	}
	RoomShownHandle.Reset();

	if (ReticleWidget)
	{
		ReticleWidget->RemoveFromParent();
		ReticleWidget = nullptr;
	}
	CrosshairViewModel = nullptr;
	HitMarkerViewModel = nullptr;

	if (CombatEventHandle.IsValid())
	{
		if (UFPSAbilitySystemComponent* ASC = GetFPSAbilitySystemComponent())
		{
			FGameplayTagContainer CombatEvents;
			CombatEvents.AddTag(TAG_Event_Hit);
			CombatEvents.AddTag(TAG_Event_Kill);
			ASC->RemoveGameplayEventTagContainerDelegate(CombatEvents, CombatEventHandle);
		}
		CombatEventHandle.Reset();
	}

	GetWorldTimerManager().ClearAllTimersForObject(this);
	Super::EndPlay(EndPlayReason);
}

void AFPSPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);   // PlayerTick only runs for local controllers; ends with UpdateRotation (look input applied)
	UpdateUICursor();
	if (CameraRecoil)
		CameraRecoil->UpdateRecoil(DeltaTime);   // after the look input: sees the player's counter-pull this frame

	// Aim presentation + weapon visuals driven by the arms (crosshair, reticle, spare magazine).
	AFPSPlayerCharacter* PlayerCharacter = GetFPSPlayerCharacter();
	const USkeletalMeshComponent* Arms = PlayerCharacter ? PlayerCharacter->GetFirstPersonArms() : nullptr;
	const UFPSArmAnimInstance* ArmAnim = Arms ? Cast<UFPSArmAnimInstance>(Arms->GetAnimInstance()) : nullptr;
	const float CrosshairOpacity = ArmAnim ? ArmAnim->GetCrosshairAlpha() : 1.f;
	if (CrosshairViewModel && !FMath::IsNearlyEqual(CrosshairViewModel->GetCrosshairOpacity(), CrosshairOpacity, 1.e-3f))
		CrosshairViewModel->SetCrosshairOpacity(CrosshairOpacity);
	if (PlayerCharacter)
	{
		PlayerCharacter->SetReticleVisibility(ArmAnim ? ArmAnim->GetReticleAlpha() : 0.f);
		PlayerCharacter->SetSpareMagazineVisible(ArmAnim && ArmAnim->IsSpareMagazineVisible());
	}
	if (CrosshairViewModel)
	{
		const float Ratio = ComputeSpreadScreenRatio();
		if (!FMath::IsNearlyEqual(CrosshairViewModel->GetSpreadScreenRatio(), Ratio, 1.e-4f))
			CrosshairViewModel->SetSpreadScreenRatio(Ratio);   // broadcasts → bound widgets update
	}
}

// =====================================================================
//  Input
// =====================================================================

void AFPSPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	UEnhancedInputComponent* EnhancedInputComponent = CastChecked<UEnhancedInputComponent>(InputComponent);

	// Continuous inputs: not abilities.
	EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AFPSPlayerController::Look);
	EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AFPSPlayerController::Move);

	// Ability inputs: one pair of handlers, the InputTag travels inside each binding.
	if (InputConfig)
	{
		for (const FFPSInputAction& Binding : InputConfig->AbilityInputActions)
		{
			if (!Binding.InputAction || !Binding.InputTag.IsValid())
				continue;

			EnhancedInputComponent->BindAction(Binding.InputAction.Get(), ETriggerEvent::Started,   this, &AFPSPlayerController::Input_AbilityInputTagPressed,  Binding.InputTag);
			EnhancedInputComponent->BindAction(Binding.InputAction.Get(), ETriggerEvent::Completed, this, &AFPSPlayerController::Input_AbilityInputTagReleased, Binding.InputTag);
			EnhancedInputComponent->BindAction(Binding.InputAction.Get(), ETriggerEvent::Canceled,  this, &AFPSPlayerController::Input_AbilityInputTagReleased, Binding.InputTag);
		}
	}
}

void AFPSPlayerController::PostProcessInput(const float DeltaTime, const bool bGamePaused)
{
	Super::PostProcessInput(DeltaTime, bGamePaused);
	if (UFPSAbilitySystemComponent* ASC = GetFPSAbilitySystemComponent())
		ASC->ProcessHeldAbilityInput();
}

void AFPSPlayerController::Look(const FInputActionValue& InputActionValue)
{
	const AFPSPlayerCharacter* PlayerCharacter = GetFPSPlayerCharacter();
	if (PlayerCharacter && PlayerCharacter->IsDead())
		return;   // frozen view while dead;
	const FVector2D LookAxisVector = InputActionValue.Get<FVector2D>();
	AddYawInput(LookAxisVector.X);
	AddPitchInput(LookAxisVector.Y);
}

void AFPSPlayerController::Move(const FInputActionValue& InputActionValue)
{
	if (AFPSPlayerCharacter* PlayerCharacter = GetFPSPlayerCharacter())
		PlayerCharacter->Move(InputActionValue.Get<FVector2D>());
}

void AFPSPlayerController::Input_AbilityInputTagPressed(FGameplayTag InputTag)
{
	if (UFPSAbilitySystemComponent* ASC = GetFPSAbilitySystemComponent())
		ASC->AbilityInputTagPressed(InputTag);
}

void AFPSPlayerController::Input_AbilityInputTagReleased(FGameplayTag InputTag)
{
	if (UFPSAbilitySystemComponent* ASC = GetFPSAbilitySystemComponent())
		ASC->AbilityInputTagReleased(InputTag);
}

// =====================================================================
//  HUD
// =====================================================================

float AFPSPlayerController::ComputeSpreadScreenRatio() const
{
	const APawn* ControlledPawn = GetPawn();
	const IFPSCombatInterface* Combat = Cast<IFPSCombatInterface>(ControlledPawn);
	if (!Combat || !PlayerCameraManager)
		return 0.f;

	// The round about to be fired is Ammo - 1; the weapon's SpreadMultiplier (aiming…) scales the cone.
	int32 RoundIndex = INDEX_NONE;
	float SpreadMultiplier = 1.f;
	if (const UAbilitySystemComponent* PawnASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(ControlledPawn))
	{
		bool bFound = false;
		const float Ammo = PawnASC->GetGameplayAttributeValue(UFPSWeaponSet::GetAmmoAttribute(), bFound);
		if (bFound)
			RoundIndex = FMath::RoundToInt(Ammo) - 1;

		const float Multiplier = PawnASC->GetGameplayAttributeValue(UFPSWeaponSet::GetSpreadMultiplierAttribute(), bFound);
		if (bFound)
			SpreadMultiplier = FMath::Max(Multiplier, 0.f);
	}

	// Same cone as the next shot: weapon stat × (1 + bloom + movement), as the Fire ability computes it.
	const FFPSAttackSpec* Spec = Combat->GetAttackSpec(TAG_Attack_Primary, RoundIndex);
	const float ExtraSpread = Combat->GetSpreadBloom() + Combat->GetMovementSpread();
	const float SpreadAngle = (Spec && Spec->Delivery)
		? Spec->Delivery->GetSpreadAngle() * SpreadMultiplier * (1.f + ExtraSpread)
		: 0.f;

	const float HalfFOV = FMath::DegreesToRadians(PlayerCameraManager->GetFOVAngle() * 0.5f);
	if (SpreadAngle <= 0.f || HalfFOV <= UE_KINDA_SMALL_NUMBER)
		return 0.f;

	// Full cone → half angle at the edge; tan projection onto the screen (horizontal FOV ↔ half width).
	return FMath::Tan(FMath::DegreesToRadians(SpreadAngle * 0.5f)) / FMath::Tan(HalfFOV);
}

// =====================================================================
//  Hit markers
// =====================================================================

void AFPSPlayerController::OnServerCombatEvent(FGameplayTag EventTag, const FGameplayEventData* Payload)
{
	if (EventTag.MatchesTagExact(TAG_Event_Kill))
		bPendingKill = true;
	else
		++PendingHitCount;

	// Everything from this frame (8 pellets, a blast on 5 enemies) becomes one marker.
	if (!bHitMarkerFlushScheduled)
	{
		bHitMarkerFlushScheduled = true;
		GetWorldTimerManager().SetTimerForNextTick(this, &AFPSPlayerController::FlushHitMarkers);
	}
}

void AFPSPlayerController::FlushHitMarkers()
{
	bHitMarkerFlushScheduled = false;
	if (PendingHitCount <= 0 && !bPendingKill)
		return;
	Client_NotifyHits(static_cast<uint8>(FMath::Min(PendingHitCount, 255)), bPendingKill);
	PendingHitCount = 0;
	bPendingKill = false;
}

void AFPSPlayerController::Client_NotifyHits_Implementation(uint8 HitCount, bool bKill)
{
	if (HitMarkerViewModel)
		HitMarkerViewModel->NotifyHits(HitCount, bKill);
}

// =====================================================================
//  Rooms
// =====================================================================

void AFPSPlayerController::HandleRoomShown(int32 Serial)
{
	Server_ReportRoomShown(Serial);   // listen host: runs locally, same path
}

void AFPSPlayerController::Server_ReportRoomShown_Implementation(int32 Serial)
{
	const AFPSGameMode* GameMode = GetWorld()->GetAuthGameMode<AFPSGameMode>();
	if (UFPSRunDirectorComponent* Director = GameMode ? GameMode->GetRunDirector() : nullptr)
		Director->NotifyPlayerRoomShown(this, Serial);
}

// =====================================================================
//  Interaction windows
// =====================================================================

void AFPSPlayerController::UpdateUICursor()
{
	// Walking away from a terminal / event re-arms its window for the next visit.
	if (bShopDismissed && !FindNearbyShop())
		bShopDismissed = false;
	if (bEventDismissed && !FindNearbyEvent())
		bEventDismissed = false;

	// The windows only exist when their CVar is on: the cursor follows the same rule.
	static const IConsoleVariable* AugmentWindowCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("fps.Debug.Augments"));
	static const IConsoleVariable* ShopWindowCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("fps.Debug.Shop"));
	static const IConsoleVariable* EventWindowCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("fps.Debug.Event"));
	const bool bAugmentWindow = !AugmentWindowCVar || AugmentWindowCVar->GetBool();
	const bool bShopWindow = !ShopWindowCVar || ShopWindowCVar->GetBool();
	const bool bEventWindow = !EventWindowCVar || EventWindowCVar->GetBool();

	const bool bWantsCursor = (bAugmentWindow && IsAugmentChoicePending())
		|| (bShopWindow && IsShopWindowOpen())
		|| (bEventWindow && IsEventWindowOpen());

	if (bWantsCursor == bUICursorActive)
		return;   // only act on the transitions
	bUICursorActive = bWantsCursor;

	if (bWantsCursor)
	{
		// Cursor free for the window: the ImGui overlay only receives the mouse when the game doesn't capture it.
		FInputModeGameAndUI InputMode;
		InputMode.SetHideCursorDuringCapture(false);
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
		SetInputMode(InputMode);
		SetShowMouseCursor(true);
		SetIgnoreLookInput(true);   // moving to a button must not turn the camera (walking still works)

		int32 ViewportWidth = 0;
		int32 ViewportHeight = 0;
		GetViewportSize(ViewportWidth, ViewportHeight);
		SetMouseLocation(ViewportWidth / 2, ViewportHeight / 2);   // the windows are centred
	}
	else
	{
		SetShowMouseCursor(false);
		SetInputMode(FInputModeGameOnly());
		ResetIgnoreLookInput();
	}
}

UFPSAugmentChoiceComponent* AFPSPlayerController::GetAugmentChoice() const
{
	const AFPSPlayerState* FPSPlayerState = GetPlayerState<AFPSPlayerState>();
	return FPSPlayerState ? FPSPlayerState->GetAugmentChoiceComponent() : nullptr;
}

bool AFPSPlayerController::IsAugmentChoicePending() const
{
	const UFPSAugmentChoiceComponent* Choice = GetAugmentChoice();
	return Choice && Choice->IsChoicePending();
}

UFPSShopComponent* AFPSPlayerController::GetShop() const
{
	const AFPSPlayerState* FPSPlayerState = GetPlayerState<AFPSPlayerState>();
	return FPSPlayerState ? FPSPlayerState->GetShopComponent() : nullptr;
}

const AFPSShopTerminal* AFPSPlayerController::FindNearbyShop() const
{
	const APawn* LocalPawn = GetPawn();
	return LocalPawn ? AFPSShopTerminal::FindNearby(GetWorld(), LocalPawn->GetActorLocation()) : nullptr;
}

bool AFPSPlayerController::IsShopWindowOpen() const
{
	const UFPSShopComponent* Shop = GetShop();
	return Shop && Shop->HasStock() && !bShopDismissed && FindNearbyShop();
}

AFPSRoomEvent* AFPSPlayerController::FindNearbyEvent() const
{
	const APawn* LocalPawn = GetPawn();
	return LocalPawn ? AFPSRoomEvent::FindNearby(GetWorld(), LocalPawn->GetActorLocation()) : nullptr;
}

bool AFPSPlayerController::IsEventWindowOpen() const
{
	return !bEventDismissed && FindNearbyEvent() != nullptr;
}

void AFPSPlayerController::Server_RoomEventAction_Implementation(AFPSRoomEvent* Event, int32 Action, int32 Value)
{
	if (Event)
		Event->HandlePlayerAction(*this, Action, Value);   // the event checks range, life, its own rules
}

// =====================================================================
//  Helpers
// =====================================================================

UFPSAbilitySystemComponent* AFPSPlayerController::GetFPSAbilitySystemComponent() const
{
	const AFPSPlayerState* FPSPlayerState = GetPlayerState<AFPSPlayerState>();
	return FPSPlayerState ? FPSPlayerState->GetFPSAbilitySystemComponent() : nullptr;
}

AFPSPlayerCharacter* AFPSPlayerController::GetFPSPlayerCharacter() const
{
	return GetPawn<AFPSPlayerCharacter>();
}

// =====================================================================
//  Debug: server RPCs
// =====================================================================

void AFPSPlayerController::Server_DebugAddUpgrade_Implementation(const UFPSRunUpgradeDefinition* Upgrade)
{
#if !UE_BUILD_SHIPPING
	if (!Upgrade || !DebugUpgrades.Contains(Upgrade))
		return;   // whitelist
	const AFPSPlayerState* FPSPlayerState = GetPlayerState<AFPSPlayerState>();
	if (UFPSLoadoutComponent* Loadout = FPSPlayerState ? FPSPlayerState->GetLoadoutComponent() : nullptr)
		Loadout->AddUpgrade(Upgrade);
#endif
}

void AFPSPlayerController::Server_DebugRemoveUpgrade_Implementation(const UFPSRunUpgradeDefinition* Upgrade)
{
#if !UE_BUILD_SHIPPING
	if (!Upgrade || !DebugUpgrades.Contains(Upgrade))
		return;
	const AFPSPlayerState* FPSPlayerState = GetPlayerState<AFPSPlayerState>();
	if (UFPSLoadoutComponent* Loadout = FPSPlayerState ? FPSPlayerState->GetLoadoutComponent() : nullptr)
		Loadout->RemoveUpgrade(Upgrade);
#endif
}

void AFPSPlayerController::Server_DebugApplyEffect_Implementation(TSubclassOf<UGameplayEffect> EffectClass)
{
#if !UE_BUILD_SHIPPING
	if (!EffectClass || !DebugEffects.Contains(EffectClass))
		return;   // whitelist: only effects configured on this controller
	UFPSAbilitySystemComponent* ASC = GetFPSAbilitySystemComponent();
	if (!ASC)
		return;
	const UGameplayEffect* EffectCDO = EffectClass->GetDefaultObject<UGameplayEffect>();
	ASC->ApplyGameplayEffectToSelf(EffectCDO, 1.f, ASC->MakeEffectContext());
#endif
}

void AFPSPlayerController::Server_DebugRemoveEffect_Implementation(TSubclassOf<UGameplayEffect> EffectClass)
{
#if !UE_BUILD_SHIPPING
	if (!EffectClass || !DebugEffects.Contains(EffectClass))
		return;
	if (UFPSAbilitySystemComponent* ASC = GetFPSAbilitySystemComponent())
		ASC->RemoveActiveGameplayEffectBySourceEffect(EffectClass, nullptr);
#endif
}

void AFPSPlayerController::Server_DebugDamageSelf_Implementation(float Damage)
{
#if !UE_BUILD_SHIPPING
	UFPSAbilitySystemComponent* ASC = GetFPSAbilitySystemComponent();
	if (!ASC || !DebugDamageEffect)
		return;
	const FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(DebugDamageEffect, 1.f, ASC->MakeEffectContext());
	if (FGameplayEffectSpec* Spec = SpecHandle.Data.Get())
	{
		Spec->SetSetByCallerMagnitude(TAG_SetByCaller_Damage, FMath::Clamp(Damage, 0.f, 10000.f));   // never trust client numbers
		ASC->ApplyGameplayEffectSpecToSelf(*Spec);
	}
#endif
}

void AFPSPlayerController::Server_DebugGiveETF_Implementation(float Amount)
{
#if !UE_BUILD_SHIPPING
	FPSEconomy::GrantETF(GetFPSAbilitySystemComponent(), FMath::Clamp(Amount, 0.f, 10000.f));   // never trust client numbers
#endif
}

void AFPSPlayerController::Server_DebugCompleteRoom_Implementation()
{
#if !UE_BUILD_SHIPPING
	const AFPSGameMode* GameMode = GetWorld()->GetAuthGameMode<AFPSGameMode>();
	if (UFPSRunDirectorComponent* Director = GameMode ? GameMode->GetRunDirector() : nullptr)
		Director->CompleteCurrentRoom();
#endif
}

void AFPSPlayerController::Server_DebugSkipRewards_Implementation()
{
#if !UE_BUILD_SHIPPING
	const AFPSGameMode* GameMode = GetWorld()->GetAuthGameMode<AFPSGameMode>();
	if (UFPSRunDirectorComponent* Director = GameMode ? GameMode->GetRunDirector() : nullptr)
		Director->SkipRewards();
#endif
}

void AFPSPlayerController::Server_DebugNextRoom_Implementation()
{
#if !UE_BUILD_SHIPPING
	const AFPSGameMode* GameMode = GetWorld()->GetAuthGameMode<AFPSGameMode>();
	if (UFPSRunDirectorComponent* Director = GameMode ? GameMode->GetRunDirector() : nullptr)
		Director->OpenNextTestRoom();
#endif
}

void AFPSPlayerController::Server_DebugChooseExit_Implementation(int32 ExitIndex)
{
#if !UE_BUILD_SHIPPING
	const AFPSGameMode* GameMode = GetWorld()->GetAuthGameMode<AFPSGameMode>();
	if (UFPSRunDirectorComponent* Director = GameMode ? GameMode->GetRunDirector() : nullptr)
		Director->ForceChooseExit(ExitIndex);
#endif
}

void AFPSPlayerController::Server_DebugRerollOffers_Implementation()
{
#if !UE_BUILD_SHIPPING
	const AFPSGameMode* GameMode = GetWorld()->GetAuthGameMode<AFPSGameMode>();
	if (UFPSRunDirectorComponent* Director = GameMode ? GameMode->GetRunDirector() : nullptr)
		Director->RerollOffers();
#endif
}

// =====================================================================
//  Debug: ImGui windows (local player only)
// =====================================================================
#if !UE_BUILD_SHIPPING && !defined(IMGUI_DISABLE)

namespace FPSDebugHud
{
	/** "SHELL_Cryo x3, Basic x2": consecutive rounds of one type form a group, next to fire first. Empty = no rounds. */
	FString BuildMagazineLine(const UFPSLoadoutComponent& Loadout, int32 Ammo)
	{
		FString Rounds;
		const UFPSWeaponModifierDefinition* GroupType = nullptr;
		int32 GroupCount = 0;
		const auto FlushGroup = [&Rounds, &GroupType, &GroupCount]()
		{
			if (GroupCount == 0)
				return;
			if (!Rounds.IsEmpty())
				Rounds += TEXT(", ");
			Rounds += FString::Printf(TEXT("%s x%d"), GroupType ? *GetNameSafe(GroupType) : TEXT("Basic"), GroupCount);
		};
		for (int32 RoundIndex = Ammo - 1; RoundIndex >= 0; --RoundIndex)   // next to fire first
		{
			const UFPSWeaponModifierDefinition* RoundType = Loadout.GetRoundType(RoundIndex);
			if (GroupCount > 0 && RoundType != GroupType)
			{
				FlushGroup();
				GroupCount = 0;
			}
			GroupType = RoundType;
			++GroupCount;
		}
		FlushGroup();
		return Rounds;
	}

	/** Full-width bar: Value, then Extra stacked after it in a second colour, out of Max; text centred on it.
	 *  bShowMax false: no "/ Max" in the text (the scale isn't a real maximum). */
	void DrawBar(const char* Label, float Value, float Extra, float Max, bool bShowMax, ImU32 Color, ImU32 ExtraColor)
	{
		const float Width = ImGui::GetContentRegionAvail().x;
		const float Height = ImGui::GetFrameHeight();
		const ImVec2 Min = ImGui::GetCursorScreenPos();
		const ImVec2 MaxCorner(Min.x + Width, Min.y + Height);
		ImDrawList* DrawList = ImGui::GetWindowDrawList();

		const float PixelsPerPoint = Max > 0.f ? Width / Max : 0.f;
		const float ValueWidth = FMath::Clamp(Value * PixelsPerPoint, 0.f, Width);
		const float ExtraWidth = FMath::Clamp(Extra * PixelsPerPoint, 0.f, Width - ValueWidth);

		DrawList->AddRectFilled(Min, MaxCorner, IM_COL32(25, 25, 25, 220), 3.f);   // empty part
		if (ValueWidth > 0.f)
			DrawList->AddRectFilled(Min, ImVec2(Min.x + ValueWidth, MaxCorner.y), Color, 3.f);
		if (ExtraWidth > 0.f)
			DrawList->AddRectFilled(ImVec2(Min.x + ValueWidth, Min.y), ImVec2(Min.x + ValueWidth + ExtraWidth, MaxCorner.y), ExtraColor, 3.f);
		DrawList->AddRect(Min, MaxCorner, IM_COL32(255, 255, 255, 80), 3.f);

		char Text[96];
		if (Extra > 0.f)
			FCStringAnsi::Snprintf(Text, sizeof(Text), "%s  %.0f (+%.0f)", Label, Value, Extra);
		else if (bShowMax)
			FCStringAnsi::Snprintf(Text, sizeof(Text), "%s  %.0f / %.0f", Label, Value, Max);
		else
			FCStringAnsi::Snprintf(Text, sizeof(Text), "%s  %.0f", Label, Value);
		const ImVec2 TextSize = ImGui::CalcTextSize(Text);
		DrawList->AddText(ImVec2(Min.x + (Width - TextSize.x) * 0.5f, Min.y + (Height - TextSize.y) * 0.5f), IM_COL32_WHITE, Text);

		ImGui::Dummy(ImVec2(Width, Height));   // the draw list doesn't move the cursor: reserve the bar's space
	}

	/** Rarity → text colour (augment choice, shop, run panel). */
	ImVec4 GetRarityColor(EFPSAugmentRarity Rarity)
	{
		switch (Rarity)
		{
		case EFPSAugmentRarity::Rare:      return ImVec4(0.35f, 0.65f, 1.f, 1.f);
		case EFPSAugmentRarity::Epic:      return ImVec4(0.75f, 0.45f, 1.f, 1.f);
		case EFPSAugmentRarity::Legendary: return ImVec4(1.f, 0.65f, 0.2f, 1.f);
		default:                           return ImVec4(0.85f, 0.85f, 0.85f, 1.f);
		}
	}

	/** "Combat - Arena 01 [ELITE]" (or "-" for a door that leads nowhere). */
	FString DescribeOffer(const FFPSRoomOffer& Offer)
	{
		if (!Offer.Room)
			return TEXT("-");
		const FString TypeName = StaticEnum<EFPSRoomType>()->GetNameStringByValue(static_cast<int64>(Offer.Room->RoomType));
		const FString RoomName = Offer.Room->DisplayName.IsEmpty() ? GetNameSafe(Offer.Room.Get()) : Offer.Room->DisplayName.ToString();
		return FString::Printf(TEXT("%s - %s%s"), *TypeName, *RoomName, Offer.bElite ? TEXT(" [ELITE]") : TEXT(""));
	}

	/** "[Rare] Cryo Shells" line + "Mod 1 / 3" + wrapped description (augment choice and shop). */
	void DrawAugmentHeader(const UFPSRunUpgradeDefinition& Augment, int32 OwnedStacks)
	{
		const FString RarityName = StaticEnum<EFPSAugmentRarity>()->GetNameStringByValue(static_cast<int64>(Augment.Rarity));
		const FString AugmentName = Augment.DisplayName.IsEmpty() ? GetNameSafe(&Augment) : Augment.DisplayName.ToString();
		ImGui::TextColored(GetRarityColor(Augment.Rarity), "[%s] %s", TCHAR_TO_UTF8(*RarityName), TCHAR_TO_UTF8(*AugmentName));
		ImGui::SameLine();
		ImGui::TextDisabled("%s  %d / %d", Augment.IsA<UFPSWeaponModifierDefinition>() ? "Mod" : "Item", OwnedStacks, Augment.MaxStacks);
		if (!Augment.Description.IsEmpty())
			ImGui::TextWrapped("%s", TCHAR_TO_UTF8(*Augment.Description.ToString()));
	}
}

// ---------- Registration ----------

void AFPSPlayerController::RegisterDebugPanels()
{
	UImGuiDebugSubsystem* Debug = GetWorld() ? GetWorld()->GetSubsystem<UImGuiDebugSubsystem>() : nullptr;
	if (!Debug)
		return;

	// The panel lambdas only hold a weak pointer: a destroyed controller draws nothing.
	const TWeakObjectPtr<AFPSPlayerController> WeakThis(this);
	const auto AddPanel = [this, Debug, WeakThis](EFPSDebugWindow Window, const TCHAR* PanelName, FDebugSectionFn DrawSection)
	{
		Debug->RegisterPanel(Window, FName(PanelName), this, [WeakThis, DrawSection]()
		{
			if (AFPSPlayerController* PC = WeakThis.Get())
				PC->DrawDebugSection(DrawSection);
		});
	};
	// Same, but only drawn while IsVisible returns true (no window at all otherwise).
	const auto AddConditionalPanel = [this, Debug, WeakThis](EFPSDebugWindow Window, const TCHAR* PanelName,
		FDebugSectionFn DrawSection, FDebugVisibilityFn IsVisible)
	{
		Debug->RegisterPanel(Window, FName(PanelName), this,
			[WeakThis, DrawSection]()
			{
				if (AFPSPlayerController* PC = WeakThis.Get())
					PC->DrawDebugSection(DrawSection);
			},
			[WeakThis, IsVisible]()
			{
				const AFPSPlayerController* PC = WeakThis.Get();
				return PC && (PC->*IsVisible)();
			});
	};

	// fps.Debug.Class
	AddPanel(EFPSDebugWindow::Class, TEXT("Actor Info"),        &AFPSPlayerController::DrawDebugActorInfo);
	AddPanel(EFPSDebugWindow::Class, TEXT("Attributes"),        &AFPSPlayerController::DrawDebugAttributes);
	AddPanel(EFPSDebugWindow::Class, TEXT("Owned Tags"),        &AFPSPlayerController::DrawDebugOwnedTags);
	AddPanel(EFPSDebugWindow::Class, TEXT("Granted Abilities"), &AFPSPlayerController::DrawDebugAbilities);
	AddPanel(EFPSDebugWindow::Class, TEXT("Weapon"),            &AFPSPlayerController::DrawDebugWeapon);
	AddPanel(EFPSDebugWindow::Class, TEXT("Active Effects"),    &AFPSPlayerController::DrawDebugActiveEffects);

	// fps.Debug.Anim
	AddPanel(EFPSDebugWindow::Anim, TEXT("Arms Animation"), &AFPSPlayerController::DrawDebugArmsAnimation);

	// fps.Debug.Cheat
	AddPanel(EFPSDebugWindow::Cheat, TEXT("Upgrades (mods + items)"), &AFPSPlayerController::DrawDebugUpgrades);
	AddPanel(EFPSDebugWindow::Cheat, TEXT("Debug Effects (server)"),  &AFPSPlayerController::DrawDebugEffectCheats);
	AddPanel(EFPSDebugWindow::Cheat, TEXT("Debug Damage (server)"),   &AFPSPlayerController::DrawDebugDamage);
	AddPanel(EFPSDebugWindow::Cheat, TEXT("Rooms (server)"),          &AFPSPlayerController::DrawDebugRoomCheats);

	// fps.Debug.Room
	AddPanel(EFPSDebugWindow::Room, TEXT("Run"),            &AFPSPlayerController::DrawDebugRunInfo);
	AddPanel(EFPSDebugWindow::Room, TEXT("Other Fighters"), &AFPSPlayerController::DrawDebugOtherFighters);

	// fps.Debug.HUD (the status window shows the same two sections as the Class window)
	AddPanel(EFPSDebugWindow::HudAmmo,   TEXT("Ammo"),           &AFPSPlayerController::DrawDebugHudAmmo);
	AddPanel(EFPSDebugWindow::HudVitals, TEXT("Vitals"),         &AFPSPlayerController::DrawDebugHudVitals);
	AddPanel(EFPSDebugWindow::HudStatus, TEXT("Owned Tags"),     &AFPSPlayerController::DrawDebugOwnedTags);
	AddPanel(EFPSDebugWindow::HudStatus, TEXT("Active Effects"), &AFPSPlayerController::DrawDebugActiveEffects);

	// Situational windows (augment choice, vote, shop, event)
	AddConditionalPanel(EFPSDebugWindow::AugmentChoice, TEXT("Choose an augment"),
		&AFPSPlayerController::DrawDebugAugmentChoice, &AFPSPlayerController::IsAugmentChoicePending);
	AddConditionalPanel(EFPSDebugWindow::RoomVote, TEXT("Next room"),
		&AFPSPlayerController::DrawDebugRoomVote, &AFPSPlayerController::IsRoomVoteOpen);
	AddConditionalPanel(EFPSDebugWindow::Shop, TEXT("Shop"),
		&AFPSPlayerController::DrawDebugShop, &AFPSPlayerController::IsShopWindowOpen);
	AddConditionalPanel(EFPSDebugWindow::RoomEvent, TEXT("Event"),
		&AFPSPlayerController::DrawDebugRoomEvent, &AFPSPlayerController::IsEventWindowOpen);
}

void AFPSPlayerController::DrawDebugSection(FDebugSectionFn DrawSection)
{
	UFPSAbilitySystemComponent* ASC = GetFPSAbilitySystemComponent();
	if (!ASC)
	{
		ImGui::TextDisabled("No AbilitySystemComponent yet (PlayerState not replicated).");
		return;
	}
	(this->*DrawSection)(*ASC);
}

bool AFPSPlayerController::IsRoomVoteOpen() const
{
	const AFPSGameState* FPSGameState = GetWorld() ? GetWorld()->GetGameState<AFPSGameState>() : nullptr;
	return FPSGameState && FPSGameState->GetRoomPhase() == EFPSRoomPhase::Exit
		&& FPSGameState->GetRoomOffers().ContainsByPredicate([](const FFPSRoomOffer& Offer) { return Offer.IsValid(); });
}

// ---------- fps.Debug.Class ----------

void AFPSPlayerController::DrawDebugActorInfo(UFPSAbilitySystemComponent& ASC)
{
	const AFPSPlayerState* FPSPlayerState = GetPlayerState<AFPSPlayerState>();
	const UFPSLoadoutComponent* Loadout = FPSPlayerState ? FPSPlayerState->GetLoadoutComponent() : nullptr;

	ImGui::Text("Owner  : %s", TCHAR_TO_UTF8(*GetNameSafe(ASC.GetOwnerActor())));
	ImGui::Text("Avatar : %s", TCHAR_TO_UTF8(*GetNameSafe(ASC.GetAvatarActor())));
	ImGui::Text("Class  : %s", TCHAR_TO_UTF8(*GetNameSafe(Loadout ? Loadout->GetClassDefinition() : nullptr)));
	ImGui::Text("Weapon : %s", TCHAR_TO_UTF8(*GetNameSafe(Loadout ? Loadout->GetWeaponDefinition() : nullptr)));
}

void AFPSPlayerController::DrawDebugAttributes(UFPSAbilitySystemComponent& ASC)
{
	ImGui::Text("Health                  : %.1f / %.1f",
		ASC.GetNumericAttribute(UFPSHealthSet::GetHealthAttribute()),
		ASC.GetNumericAttribute(UFPSHealthSet::GetMaxHealthAttribute()));
	ImGui::Text("Shield (+temp) / Armor  : %.1f (+%.1f) / %.1f",
		ASC.GetNumericAttribute(UFPSHealthSet::GetShieldAttribute()),
		ASC.GetNumericAttribute(UFPSHealthSet::GetTemporaryShieldAttribute()),
		ASC.GetNumericAttribute(UFPSHealthSet::GetArmorAttribute()));
	ImGui::Text("MoveSpeedMultiplier     : %.2f (max %.2f)",
		ASC.GetNumericAttribute(UFPSMovementSet::GetMoveSpeedMultiplierAttribute()),
		ASC.GetNumericAttribute(UFPSMovementSet::GetMaxMoveSpeedMultiplierAttribute()));
	ImGui::Text("WalkSpeed / SprintSpeed : %.0f / %.0f",
		ASC.GetNumericAttribute(UFPSMovementSet::GetWalkSpeedAttribute()),
		ASC.GetNumericAttribute(UFPSMovementSet::GetSprintSpeedAttribute()));
	ImGui::Text("FireRate / DamageMult   : %.1f / %.2f",
		ASC.GetNumericAttribute(UFPSWeaponSet::GetFireRateAttribute()),
		ASC.GetNumericAttribute(UFPSWeaponSet::GetDamageMultiplierAttribute()));
	ImGui::Text("ProjSpeed / BlastRadius : x%.2f / x%.2f",
		ASC.GetNumericAttribute(UFPSWeaponSet::GetProjectileSpeedMultiplierAttribute()),
		ASC.GetNumericAttribute(UFPSWeaponSet::GetExplosionRadiusMultiplierAttribute()));
	ImGui::Text("Spread                  : x%.2f",
		ASC.GetNumericAttribute(UFPSWeaponSet::GetSpreadMultiplierAttribute()));
	ImGui::Text("Ammo                    : %.0f / %.0f",
		ASC.GetNumericAttribute(UFPSWeaponSet::GetAmmoAttribute()),
		ASC.GetNumericAttribute(UFPSWeaponSet::GetMagazineSizeAttribute()));
	ImGui::Text("Energy                  : %.1f / %.1f",
		ASC.GetNumericAttribute(UFPSEnergySet::GetEnergyAttribute()),
		ASC.GetNumericAttribute(UFPSEnergySet::GetMaxEnergyAttribute()));
	ImGui::Text("ETF (gain x)            : %.0f (x%.2f)",
		ASC.GetNumericAttribute(UFPSEconomySet::GetETFAttribute()),
		ASC.GetNumericAttribute(UFPSEconomySet::GetETFGainMultiplierAttribute()));
}

void AFPSPlayerController::DrawDebugOwnedTags(UFPSAbilitySystemComponent& ASC)
{
	const FGameplayTagContainer& OwnedTags = ASC.GetOwnedGameplayTags();
	if (OwnedTags.IsEmpty())
		ImGui::TextDisabled("<none>");
	for (const FGameplayTag& Tag : OwnedTags)
		ImGui::Text("%s  (x%d)", TCHAR_TO_UTF8(*Tag.ToString()), ASC.GetTagCount(Tag));
}

void AFPSPlayerController::DrawDebugAbilities(UFPSAbilitySystemComponent& ASC)
{
	const TArray<FGameplayAbilitySpec>& Specs = ASC.GetActivatableAbilities();
	if (Specs.IsEmpty())
		ImGui::TextDisabled("<none>");
	for (const FGameplayAbilitySpec& Spec : Specs)
	{
		ImGui::Text("%s %s  Lv%d  [%s]",
			Spec.IsActive() ? "[ACTIVE]" : "        ",
			TCHAR_TO_UTF8(*GetNameSafe(Spec.Ability)),
			Spec.Level,
			TCHAR_TO_UTF8(*Spec.GetDynamicSpecSourceTags().ToStringSimple()));
	}
}

void AFPSPlayerController::DrawDebugWeapon(UFPSAbilitySystemComponent& ASC)
{
	const AFPSPlayerState* FPSPlayerState = GetPlayerState<AFPSPlayerState>();
	const UFPSLoadoutComponent* Loadout = FPSPlayerState ? FPSPlayerState->GetLoadoutComponent() : nullptr;
	const FFPSAttackSpec* Spec = Loadout ? Loadout->GetResolvedAttackSpec() : nullptr;
	if (!Spec)
	{
		ImGui::TextDisabled("<no weapon>");
		return;
	}

	ImGui::Text("Delivery : %s", TCHAR_TO_UTF8(*(Spec->Delivery ? Spec->Delivery->GetClass()->GetName() : FString(TEXT("<none>")))));

	const int32 Ammo = FMath::RoundToInt(ASC.GetNumericAttribute(UFPSWeaponSet::GetAmmoAttribute()));
	const FString Rounds = FPSDebugHud::BuildMagazineLine(*Loadout, Ammo);
	// Wrapped: a long mixed magazine adds lines instead of widening the window.
	ImGui::TextWrapped("Magazine (next first): %s", Rounds.IsEmpty() ? "<empty>" : TCHAR_TO_UTF8(*Rounds));
	for (const FFPSHitPayload& Payload : Spec->Payloads)
		ImGui::Text("  Payload : %s  %.1f", TCHAR_TO_UTF8(*GetNameSafe(Payload.Effect.Get())), Payload.Magnitude.GetValueAtLevel(1.f));
}

void AFPSPlayerController::DrawDebugActiveEffects(UFPSAbilitySystemComponent& ASC)
{
	const float WorldTime = GetWorld()->GetTimeSeconds();
	const TArray<FActiveGameplayEffectHandle> Handles = ASC.GetActiveEffects(FGameplayEffectQuery());
	if (Handles.IsEmpty())
		ImGui::TextDisabled("<none>");
	for (const FActiveGameplayEffectHandle& Handle : Handles)
	{
		const FActiveGameplayEffect* ActiveGE = ASC.GetActiveGameplayEffect(Handle);
		if (!ActiveGE)
			continue;
		const FString EffectName = GetNameSafe(ActiveGE->Spec.Def);
		if (ActiveGE->GetDuration() < 0.f)
			ImGui::Text("%s  (infinite)", TCHAR_TO_UTF8(*EffectName));
		else
			ImGui::Text("%s  (%.1fs left)", TCHAR_TO_UTF8(*EffectName), ActiveGE->GetTimeRemaining(WorldTime));
	}
}

// ---------- fps.Debug.Anim ----------

void AFPSPlayerController::DrawDebugArmsAnimation(UFPSAbilitySystemComponent& ASC)
{
	const AFPSPlayerCharacter* PlayerCharacter = GetFPSPlayerCharacter();
	const USkeletalMeshComponent* Arms = PlayerCharacter ? PlayerCharacter->GetFirstPersonArms() : nullptr;
	const UFPSArmAnimInstance* ArmAnim = Arms ? Cast<UFPSArmAnimInstance>(Arms->GetAnimInstance()) : nullptr;
	if (!ArmAnim)
	{
		ImGui::TextDisabled("<arms AnimBP is not an FPSArmAnimInstance>");
		return;
	}

	// Debug read from the game thread: values are from the last completed anim update.
	const UFPSWeaponDefinition* Weapon = ArmAnim->GetCachedWeapon();
	const FFPSArmAnimInputs& AnimInputs = ArmAnim->GetInputs();

	// ---------- Inputs (game-thread snapshot) ----------
	ImGui::SeparatorText("Inputs");
	ImGui::Text("Weapon : %s", TCHAR_TO_UTF8(*GetNameSafe(Weapon)));
	ImGui::Text("Snapshot : %s", AnimInputs.bValid ? "valid" : "INVALID (preview / no character)");
	ImGui::Text("Speed : %.0f / %.0f   Vertical : %.0f",
		AnimInputs.Velocity.Size2D(), AnimInputs.MaxSpeed, AnimInputs.Velocity.Z);
	ImGui::Text("State : %s%s%s%s%s%s",
		AnimInputs.bIsOnGround ? "[ground] " : "[air] ",
		AnimInputs.bIsFalling ? "[falling] " : "",
		AnimInputs.bIsAiming ? "[aiming] " : "",
		AnimInputs.bIsSprinting ? "[sprinting] " : "",
		AnimInputs.bIsReloading ? "[reloading] " : "",
		AnimInputs.bIsRebolting ? "[rebolting]" : "");
	ImGui::Text("Control rot : P %.1f  Y %.1f", AnimInputs.ControlRotation.Pitch, AnimInputs.ControlRotation.Yaw);

	// ---------- Blend weights ----------
	ImGui::SeparatorText("Weights");
	ImGui::Text("Aim alpha     %.2f   Align %.2f", ArmAnim->GetAimAlpha(), ArmAnim->GetAimAlignAlpha());
	ImGui::Text("Sprint alpha  %.2f   Left hand IK %.2f", ArmAnim->GetSprintAlpha(), ArmAnim->GetLeftHandIKAlpha());
	ImGui::Text("Move alpha    %.2f", ArmAnim->GetMoveAlpha());
	ImGui::Text("Sway scale    %.2f", ArmAnim->GetSwayScale());
	ImGui::Text("Action alpha  %.2f", ArmAnim->GetActionAlpha());

	// ---------- Individual layers ----------
	ImGui::SeparatorText("Layers (view space)");
	const FVector& LookLocation = ArmAnim->GetLookSwayLocation();
	const FVector& LookRotation = ArmAnim->GetLookSwayRotation();
	ImGui::Text("Look sway  loc %.2f %.2f %.2f   rot P %.2f Y %.2f R %.2f",
		LookLocation.X, LookLocation.Y, LookLocation.Z, LookRotation.X, LookRotation.Y, LookRotation.Z);

	const FVector& JumpLandOffset = ArmAnim->GetJumpLandLocation();
	ImGui::Text("Jump/land  loc %.2f %.2f %.2f   %s",
		JumpLandOffset.X, JumpLandOffset.Y, JumpLandOffset.Z, ArmAnim->IsOnGroundForAnim() ? "[ground]" : "[air]");

	const FVector& RecoilLoc = ArmAnim->GetRecoilLocation();
	const FVector& RecoilRot = ArmAnim->GetRecoilRotation();
	ImGui::Text("Recoil     loc %.2f %.2f %.2f   rot P %.2f Y %.2f R %.2f   shots %d",
		RecoilLoc.X, RecoilLoc.Y, RecoilLoc.Z, RecoilRot.X, RecoilRot.Y, RecoilRot.Z, AnimInputs.ShotCount);

	if (CameraRecoil)
	{
		const FVector& ViewKick = CameraRecoil->GetKickOffset();
		ImGui::Text("Camera     kick P %.2f Y %.2f   burst %d   %s",
			ViewKick.X, ViewKick.Y, CameraRecoil->GetBurstShotCount(),
			CameraRecoil->IsRecovering() ? "[recovering]" : "");
	}

	// ---------- Aim / sight ----------
	ImGui::SeparatorText("Aim");
	const FVector& AimLoc = ArmAnim->GetAimGunLocation();
	const FVector& DipLoc = ArmAnim->GetAimDipLocation();
	ImGui::Text("Align %.2f  %s   root %.1f %.1f %.1f   dip %.2f %.2f %.2f",
		ArmAnim->GetAimAlignAlpha(), AnimInputs.bHasSight ? "[sight]" : "[NO SIGHT]",
		AimLoc.X, AimLoc.Y, AimLoc.Z, DipLoc.X, DipLoc.Y, DipLoc.Z);
	const FVector SightLoc = AnimInputs.SightInWeaponRoot.GetLocation();
	const FRotator SightRot = AnimInputs.SightInWeaponRoot.Rotator();
	ImGui::Text("Sight/root loc %.1f %.1f %.1f   rot P %.1f Y %.1f R %.1f",
		SightLoc.X, SightLoc.Y, SightLoc.Z, SightRot.Pitch, SightRot.Yaw, SightRot.Roll);

	// ---------- Actions (reload / rechamber) ----------
	ImGui::SeparatorText("Action");
	ImGui::Text("Action %s   time %.2f   phase %.2f",
		TCHAR_TO_UTF8(*StaticEnum<EFPSArmAction>()->GetNameStringByValue(static_cast<int64>(ArmAnim->GetArmAction()))),
		ArmAnim->GetActionTime(), ArmAnim->GetActionNormalizedTime());
	ImGui::Text("Reload     time %.2f s   (seq %.2f s, start %.2f%s, loop %.2f, end %.2f)",
		AnimInputs.ReloadTime, AnimInputs.ReloadLength,
		AnimInputs.ReloadStartLength, AnimInputs.bReloadStartLoadsRound ? " =round" : "",
		AnimInputs.ReloadLoopLength, AnimInputs.ReloadEndLength);
	ImGui::Text("Reload end rate x%.2f", ArmAnim->GetEndPlayRate());
	ImGui::Text("Rechamber  duration %.2f s   sequence %.2f s",
		AnimInputs.RechamberDuration, AnimInputs.RechamberLength);
	ImGui::Text("Spare magazine : %s", ArmAnim->IsSpareMagazineVisible() ? "SHOWN" : "hidden");

	// ---------- HUD driven by the arms ----------
	ImGui::SeparatorText("HUD");
	ImGui::Text("Crosshair %.2f   Reticle %.2f", ArmAnim->GetCrosshairAlpha(), ArmAnim->GetReticleAlpha());

	// ---------- Spread (same values as the next shot) ----------
	const float Bloom = PlayerCharacter->GetSpreadBloom();
	const float MovementSpread = PlayerCharacter->GetMovementSpread();
	ImGui::Text("Spread  bloom +%.0f%%   movement +%.0f%%   total x%.2f",
		Bloom * 100.f, MovementSpread * 100.f, 1.f + Bloom + MovementSpread);

	// ---------- Final offset ----------
	ImGui::SeparatorText("Weapon offset (sum of all layers)");
	const FVector& OffsetLocation = ArmAnim->GetWeaponOffsetLocation();
	const FRotator& OffsetRotation = ArmAnim->GetWeaponOffsetRotation();
	ImGui::Text("View loc      : %.2f %.2f %.2f", OffsetLocation.X, OffsetLocation.Y, OffsetLocation.Z);
	ImGui::Text("View rot      : P %.2f  Y %.2f  R %.2f", OffsetRotation.Pitch, OffsetRotation.Yaw, OffsetRotation.Roll);

	const FVector& ComponentLocation = ArmAnim->GetComponentOffsetLocation();
	const FRotator& ComponentRotation = ArmAnim->GetComponentOffsetRotation();
	ImGui::Text("Component loc : %.2f %.2f %.2f", ComponentLocation.X, ComponentLocation.Y, ComponentLocation.Z);
	ImGui::Text("Component rot : P %.2f  Y %.2f  R %.2f", ComponentRotation.Pitch, ComponentRotation.Yaw, ComponentRotation.Roll);

	// ---------- Class state offsets ----------
	const TArray<float>& StateAlphas = ArmAnim->GetStateOffsetAlphas();
	const FFPSWeaponProceduralAnimSettings* ProceduralAnim = Weapon ? Weapon->GetProceduralAnim() : nullptr;
	if (ProceduralAnim && !ProceduralAnim->StateOffsets.IsEmpty())
	{
		ImGui::SeparatorText("State offsets");
		const TArray<FFPSProcStateOffset>& StateOffsets = ProceduralAnim->StateOffsets;
		for (int32 Index = 0; Index < StateOffsets.Num(); ++Index)
		{
			const float StateAlpha = StateAlphas.IsValidIndex(Index) ? StateAlphas[Index] : 0.f;
			const bool bActive = AnimInputs.ActiveStateOffsets.IsValidIndex(Index) && AnimInputs.ActiveStateOffsets[Index];
			ImGui::Text("%s %s  %.2f",
				bActive ? "[ON] " : "     ",
				TCHAR_TO_UTF8(*StateOffsets[Index].StateTag.ToString()),
				StateAlpha);
		}
	}
}

// ---------- fps.Debug.Cheat ----------

void AFPSPlayerController::DrawDebugUpgrades(UFPSAbilitySystemComponent& ASC)
{
	const AFPSPlayerState* FPSPlayerState = GetPlayerState<AFPSPlayerState>();
	const UFPSLoadoutComponent* Loadout = FPSPlayerState ? FPSPlayerState->GetLoadoutComponent() : nullptr;
	if (!Loadout)
	{
		ImGui::TextDisabled("<no loadout>");
		return;
	}
	if (DebugUpgrades.IsEmpty())
		ImGui::TextDisabled("<fill Debug Upgrades on the controller BP>");

	for (const TObjectPtr<const UFPSRunUpgradeDefinition>& Upgrade : DebugUpgrades)
	{
		if (!Upgrade)
			continue;
		const FString UpgradeName = GetNameSafe(Upgrade);
		const char* Kind = Upgrade->IsA<UFPSWeaponModifierDefinition>() ? "Mod " : "Item";
		ImGui::PushID(TCHAR_TO_UTF8(*UpgradeName));
		if (ImGui::Button("Add"))
			Server_DebugAddUpgrade(Upgrade);
		ImGui::SameLine();
		if (ImGui::Button("Remove"))
			Server_DebugRemoveUpgrade(Upgrade);
		ImGui::SameLine();
		ImGui::Text("[%s] %s  %d / %d", Kind, TCHAR_TO_UTF8(*UpgradeName), Loadout->GetUpgradeStacks(Upgrade), Upgrade->MaxStacks);
		ImGui::PopID();
	}
}

void AFPSPlayerController::DrawDebugEffectCheats(UFPSAbilitySystemComponent& ASC)
{
	if (DebugEffects.IsEmpty())
		ImGui::TextDisabled("<fill Debug Effects on the controller BP>");

	for (const TSubclassOf<UGameplayEffect>& EffectClass : DebugEffects)
	{
		if (!EffectClass)
			continue;
		const FString EffectName = EffectClass->GetName();
		ImGui::PushID(TCHAR_TO_UTF8(*EffectName));
		if (ImGui::Button("Apply"))
			Server_DebugApplyEffect(EffectClass);
		ImGui::SameLine();
		if (ImGui::Button("Remove"))
			Server_DebugRemoveEffect(EffectClass);
		ImGui::SameLine();
		ImGui::TextUnformatted(TCHAR_TO_UTF8(*EffectName));
		ImGui::PopID();
	}
}

void AFPSPlayerController::DrawDebugDamage(UFPSAbilitySystemComponent& ASC)
{
	ImGui::SliderFloat("Raw damage", &DebugDamageAmount, 1.f, 500.f, "%.0f");
	if (ImGui::Button("Damage self"))
		Server_DebugDamageSelf(DebugDamageAmount);
	ImGui::SameLine();
	ImGui::Text("Health %.1f  Shield %.1f (+%.1f)",
		ASC.GetNumericAttribute(UFPSHealthSet::GetHealthAttribute()),
		ASC.GetNumericAttribute(UFPSHealthSet::GetShieldAttribute()),
		ASC.GetNumericAttribute(UFPSHealthSet::GetTemporaryShieldAttribute()));
}

void AFPSPlayerController::DrawDebugRoomCheats(UFPSAbilitySystemComponent& ASC)
{
	// The phase is replicated: each button is only enabled when the server would accept it.
	const AFPSGameState* FPSGameState = GetWorld()->GetGameState<AFPSGameState>();
	const EFPSRoomPhase Phase = FPSGameState ? FPSGameState->GetRoomPhase() : EFPSRoomPhase::None;
	ImGui::TextDisabled("phase %s", TCHAR_TO_UTF8(*StaticEnum<EFPSRoomPhase>()->GetNameStringByValue(static_cast<int64>(Phase))));

	ImGui::BeginDisabled(Phase != EFPSRoomPhase::Challenge);
	if (ImGui::Button("Complete room"))
		Server_DebugCompleteRoom();   // the challenge counts as beaten, its enemies are removed
	ImGui::EndDisabled();

	ImGui::SameLine();
	ImGui::BeginDisabled(Phase != EFPSRoomPhase::Reward);
	if (ImGui::Button("Skip rewards"))
		Server_DebugSkipRewards();    // pending augment choices dropped, straight to Exit
	ImGui::EndDisabled();

	ImGui::SameLine();
	ImGui::BeginDisabled(Phase != EFPSRoomPhase::Exit);
	if (ImGui::Button("Next test room"))
		Server_DebugNextRoom();       // test path only (no Floor): exit 0 → next TestRoomSequence entry
	ImGui::EndDisabled();

	ImGui::SameLine();
	if (ImGui::Button("+100 ETF"))
		Server_DebugGiveETF(100.f);

	// Floor mode: pick a door directly (solo testing), or roll new offers.
	if (!FPSGameState)
		return;
	const TArray<FFPSRoomOffer>& Offers = FPSGameState->GetRoomOffers();
	for (int32 ExitIndex = 0; ExitIndex < Offers.Num(); ++ExitIndex)
	{
		if (!Offers[ExitIndex].IsValid())
			continue;
		ImGui::PushID(ExitIndex);
		ImGui::BeginDisabled(Phase != EFPSRoomPhase::Exit);
		if (ImGui::Button("Take"))
			Server_DebugChooseExit(ExitIndex);
		ImGui::EndDisabled();
		ImGui::SameLine();
		ImGui::Text("Door %d : %s", ExitIndex + 1, TCHAR_TO_UTF8(*FPSDebugHud::DescribeOffer(Offers[ExitIndex])));
		ImGui::PopID();
	}
	if (ImGui::Button("Reroll offers"))
		Server_DebugRerollOffers();
}

// ---------- fps.Debug.Room ----------

void AFPSPlayerController::DrawDebugRunInfo(UFPSAbilitySystemComponent& ASC)
{
	UWorld* World = GetWorld();
	const AFPSGameState* FPSGameState = World ? World->GetGameState<AFPSGameState>() : nullptr;
	if (!FPSGameState)
	{
		ImGui::TextDisabled("<GameState is not an AFPSGameState>");
		return;
	}

	// ---------- Replicated: identical on every machine ----------
	ImGui::SeparatorText("Room (replicated)");
	const FFPSRoomInstance& Room = FPSGameState->GetCurrentRoom();
	const UFPSRoomDefinition* Definition = Room.Definition.Get();
	ImGui::Text("Room       : #%d  %s%s", Room.Serial, TCHAR_TO_UTF8(*GetNameSafe(Definition)), Room.bElite ? "  [ELITE]" : "");
	ImGui::Text("Type       : %s", Definition
		? TCHAR_TO_UTF8(*StaticEnum<EFPSRoomType>()->GetNameStringByValue(static_cast<int64>(Definition->RoomType)))
		: "-");
	ImGui::Text("Phase      : %s",
		TCHAR_TO_UTF8(*StaticEnum<EFPSRoomPhase>()->GetNameStringByValue(static_cast<int64>(FPSGameState->GetRoomPhase()))));
	ImGui::Text("Players in : #%d", FPSGameState->GetPlayersRoomSerial());

	// ---------- This machine's streaming (differs per client while a room loads) ----------
	ImGui::SeparatorText("Streamed on this machine");
	if (const UFPSRoomStreamingSubsystem* RoomStreaming = World->GetSubsystem<UFPSRoomStreamingSubsystem>())
	{
		const TMap<int32, FFPSRoomInstance>& Loaded = RoomStreaming->GetLoadedRoomInstances();
		if (Loaded.IsEmpty())
			ImGui::TextDisabled("<none>");
		for (const TPair<int32, FFPSRoomInstance>& Pair : Loaded)
		{
			ImGui::Text("#%d  %s  %s%s", Pair.Key, TCHAR_TO_UTF8(*GetNameSafe(Pair.Value.Definition.Get())),
				RoomStreaming->IsRoomShown(Pair.Key) ? "shown" : "loading...", Pair.Value.bElite ? "  [ELITE]" : "");
		}
	}

	// ---------- Players (replicated: who the team is waiting for, wallets) ----------
	ImGui::SeparatorText("Players");
	for (const TObjectPtr<APlayerState>& TeamPlayerState : FPSGameState->PlayerArray)
	{
		const AFPSPlayerState* OtherState = Cast<AFPSPlayerState>(TeamPlayerState.Get());
		const UFPSAugmentChoiceComponent* Choice = OtherState ? OtherState->GetAugmentChoiceComponent() : nullptr;
		if (!Choice)
			continue;
		ImGui::Text("%s : %s   ETF %.0f", TCHAR_TO_UTF8(*OtherState->GetPlayerName()),
			Choice->IsChoicePending() ? "CHOOSING" : "done", FPSEconomy::GetETF(OtherState->GetAbilitySystemComponent()));
		if (const UFPSRunUpgradeDefinition* LastChosen = Choice->GetLastChosen())
		{
			ImGui::SameLine();
			ImGui::TextColored(FPSDebugHud::GetRarityColor(LastChosen->Rarity), "  last: %s", TCHAR_TO_UTF8(*GetNameSafe(LastChosen)));
		}
	}

	// ---------- Server only (listen host / standalone) ----------
	const AFPSGameMode* GameMode = World->GetAuthGameMode<AFPSGameMode>();
	if (!GameMode)
	{
		ImGui::TextDisabled("Director / encounter: server only.");
		return;
	}
	ImGui::SeparatorText("Director (server)");
	if (const UFPSRunDirectorComponent* Director = GameMode->GetRunDirector())
	{
		const AFPSRoomChallenge* Challenge = Director->GetActiveChallenge();
		ImGui::Text("Transition : %s", TCHAR_TO_UTF8(Director->GetTransitionStepName()));
		ImGui::Text("Challenge  : %s%s", TCHAR_TO_UTF8(*GetNameSafe(Challenge)), Challenge && Challenge->IsRunning() ? "  [running]" : "");
		if (const UFPSFloorDefinition* RunFloor = Director->GetFloor())
		{
			ImGui::Text("Floor      : %s   room %d / %d   shops %d / %d   seed %d%s",
				TCHAR_TO_UTF8(*GetNameSafe(RunFloor)), Director->GetFloorRoomIndex(), RunFloor->RoomCount,
				Director->GetShopsVisited(), RunFloor->MaxShops, Director->GetActiveSeed(),
				Director->IsFloorComplete() ? "   [COMPLETE]" : "");
		}
		else
		{
			ImGui::TextDisabled("Floor      : none (test path)");
		}
	}
	if (const UFPSSpawnDirectorComponent* Spawner = GameMode->GetSpawnDirector())
	{
		ImGui::Text("Encounter  : %s   credits %.0f   alive %d   difficulty %.2f",
			Spawner->IsEncounterActive() ? "ACTIVE" : "off",
			Spawner->GetCredits(), Spawner->GetAliveEnemyCount(), Spawner->GetDifficulty());
	}
}

void AFPSPlayerController::DrawDebugOtherFighters(UFPSAbilitySystemComponent& ASC)
{
	// What THIS machine knows about everyone else: replicated State/Status tags and health.
	FGameplayTagContainer ShownRoots;
	ShownRoots.AddTag(TAG_State);
	ShownRoots.AddTag(TAG_Status);

	TArray<UFPSAbilitySystemComponent*> AllASCs;
	if (const UFPSAbilitySystemRegistry* Registry = GetWorld() ? GetWorld()->GetSubsystem<UFPSAbilitySystemRegistry>() : nullptr)
		Registry->GetAll(AllASCs);

	bool bAnyOther = false;
	for (const UFPSAbilitySystemComponent* OtherASC : AllASCs)
	{
		if (!OtherASC || OtherASC == &ASC)
			continue;   // ourselves: see fps.Debug.Class
		bAnyOther = true;

		const AActor* OtherAvatar = OtherASC->GetAvatarActor();
		const FString FighterName = GetNameSafe(OtherAvatar ? OtherAvatar : OtherASC->GetOwnerActor());
		const FGameplayTagContainer Shown = OtherASC->GetOwnedGameplayTags().Filter(ShownRoots);

		ImGui::Text("%s  HP %.0f / %.0f : %s",
			TCHAR_TO_UTF8(*FighterName),
			OtherASC->GetNumericAttribute(UFPSHealthSet::GetHealthAttribute()),
			OtherASC->GetNumericAttribute(UFPSHealthSet::GetMaxHealthAttribute()),
			Shown.IsEmpty() ? "<none>" : TCHAR_TO_UTF8(*Shown.ToStringSimple()));
	}
	if (!bAnyOther)
		ImGui::TextDisabled("<none>");
}

// ---------- fps.Debug.HUD ----------

void AFPSPlayerController::DrawDebugHudAmmo(UFPSAbilitySystemComponent& ASC)
{
	const int32 Ammo = FMath::RoundToInt(ASC.GetNumericAttribute(UFPSWeaponSet::GetAmmoAttribute()));
	const int32 MagazineSize = FMath::RoundToInt(ASC.GetNumericAttribute(UFPSWeaponSet::GetMagazineSizeAttribute()));

	// Big count, tinted as the magazine runs low: white, orange at 25 % or less, red when empty.
	const float AmmoRatio = MagazineSize > 0 ? static_cast<float>(Ammo) / static_cast<float>(MagazineSize) : 0.f;
	const ImVec4 CountColor = Ammo <= 0 ? ImVec4(1.f, 0.3f, 0.3f, 1.f)
		: AmmoRatio <= 0.25f ? ImVec4(1.f, 0.65f, 0.2f, 1.f)
		: ImVec4(1.f, 1.f, 1.f, 1.f);
	ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 2.2f);   // same font, bigger (dynamic font sizes, ImGui 1.92)
	ImGui::TextColored(CountColor, "%d", Ammo);
	ImGui::PopFont();
	ImGui::SameLine();
	ImGui::TextDisabled("/ %d", MagazineSize);
	if (ASC.HasMatchingGameplayTag(TAG_State_Reloading))
	{
		ImGui::SameLine();
		ImGui::TextColored(ImVec4(1.f, 0.85f, 0.3f, 1.f), "RELOADING");
	}

	const AFPSPlayerState* FPSPlayerState = GetPlayerState<AFPSPlayerState>();
	const UFPSLoadoutComponent* Loadout = FPSPlayerState ? FPSPlayerState->GetLoadoutComponent() : nullptr;
	const FString Rounds = Loadout ? FPSDebugHud::BuildMagazineLine(*Loadout, Ammo) : FString();
	ImGui::TextWrapped("Magazine: %s", Rounds.IsEmpty() ? "<empty>" : TCHAR_TO_UTF8(*Rounds));
}

void AFPSPlayerController::DrawDebugHudVitals(UFPSAbilitySystemComponent& ASC)
{
	const float Health          = ASC.GetNumericAttribute(UFPSHealthSet::GetHealthAttribute());
	const float MaxHealth       = ASC.GetNumericAttribute(UFPSHealthSet::GetMaxHealthAttribute());
	const float Shield          = ASC.GetNumericAttribute(UFPSHealthSet::GetShieldAttribute());
	const float TemporaryShield = ASC.GetNumericAttribute(UFPSHealthSet::GetTemporaryShieldAttribute());
	const float Energy          = ASC.GetNumericAttribute(UFPSEnergySet::GetEnergyAttribute());
	const float MaxEnergy       = ASC.GetNumericAttribute(UFPSEnergySet::GetMaxEnergyAttribute());

	FPSDebugHud::DrawBar("Health", Health, 0.f, MaxHealth, /*bShowMax=*/true, IM_COL32(205, 60, 60, 255), 0);
	// No MaxShield attribute: scaled on MaxHealth (1 shield point = 1 hit point), widened if the shields exceed it.
	// Temporary shield (absorbed first) is the lighter segment after the regular one.
	const float ShieldScale = FMath::Max(MaxHealth, Shield + TemporaryShield);
	FPSDebugHud::DrawBar("Shield", Shield, TemporaryShield, ShieldScale, /*bShowMax=*/false,
		IM_COL32(70, 150, 230, 255), IM_COL32(160, 220, 255, 255));
	FPSDebugHud::DrawBar("Energy", Energy, 0.f, MaxEnergy, /*bShowMax=*/true, IM_COL32(230, 190, 50, 255), 0);
	ImGui::Text("ETF  %.0f", FPSEconomy::GetETF(&ASC));
}

// ---------- fps.Debug.Augments ----------

void AFPSPlayerController::DrawDebugAugmentChoice(UFPSAbilitySystemComponent& ASC)
{
	UFPSAugmentChoiceComponent* Choice = GetAugmentChoice();
	if (!Choice || !Choice->IsChoicePending())
		return;

	const TArray<TObjectPtr<const UFPSRunUpgradeDefinition>>& Offers = Choice->GetOffers();
	if (Offers.IsEmpty())
	{
		ImGui::TextDisabled("Receiving offers...");   // "pending" can replicate a frame before the offers
		return;
	}

	const AFPSPlayerState* FPSPlayerState = GetPlayerState<AFPSPlayerState>();
	const UFPSLoadoutComponent* Loadout = FPSPlayerState ? FPSPlayerState->GetLoadoutComponent() : nullptr;
	for (int32 Index = 0; Index < Offers.Num(); ++Index)
	{
		const UFPSRunUpgradeDefinition* Offer = Offers[Index];
		if (!Offer)
			continue;
		ImGui::PushID(Index);
		FPSDebugHud::DrawAugmentHeader(*Offer, Loadout ? Loadout->GetUpgradeStacks(Offer) : 0);
		if (ImGui::Button("Choose", ImVec2(-FLT_MIN, 0.f)))
			Choice->Server_ChooseAugment(Index);   // the window closes when "pending" replicates back as false
		ImGui::Separator();
		ImGui::PopID();
	}
}

// ---------- fps.Debug.Vote ----------

void AFPSPlayerController::DrawDebugRoomVote(UFPSAbilitySystemComponent& ASC)
{
	const AFPSGameState* FPSGameState = GetWorld()->GetGameState<AFPSGameState>();
	if (!FPSGameState)
		return;

	const TArray<FFPSRoomOffer>& Offers = FPSGameState->GetRoomOffers();
	const TArray<int32>& Votes = FPSGameState->GetExitVotes();
	for (int32 ExitIndex = 0; ExitIndex < Offers.Num(); ++ExitIndex)
	{
		const FFPSRoomOffer& Offer = Offers[ExitIndex];
		if (!Offer.IsValid())
			continue;
		const int32 VoteCount = Votes.IsValidIndex(ExitIndex) ? Votes[ExitIndex] : 0;
		const ImVec4 Color = Offer.bElite ? ImVec4(1.f, 0.55f, 0.25f, 1.f) : ImVec4(0.9f, 0.9f, 0.9f, 1.f);
		ImGui::TextColored(Color, "Door %d : %s", ExitIndex + 1, TCHAR_TO_UTF8(*FPSDebugHud::DescribeOffer(Offer)));
		ImGui::SameLine();
		ImGui::TextDisabled("  %d vote%s", VoteCount, VoteCount == 1 ? "" : "s");
	}

	ImGui::Separator();
	const double Now = FPSGameState->GetServerWorldTimeSeconds();
	if (FPSGameState->GetConsensusTime() >= 0.f)
		ImGui::Text("Everyone agrees: opening in %.0f s", FMath::Max(FPSGameState->GetConsensusTime() - Now, 0.0));
	else if (FPSGameState->GetVoteDeadline() >= 0.f)
		ImGui::Text("Vote ends in %.0f s (majority wins)", FMath::Max(FPSGameState->GetVoteDeadline() - Now, 0.0));
	else
		ImGui::TextDisabled("Walk up to a door to vote.");
}

// ---------- fps.Debug.Shop ----------

void AFPSPlayerController::DrawDebugShop(UFPSAbilitySystemComponent& ASC)
{
	UFPSShopComponent* Shop = GetShop();
	if (!Shop)
		return;

	const float Wallet = FPSEconomy::GetETF(&ASC);
	ImGui::Text("ETF : %.0f", Wallet);
	ImGui::Separator();

	const AFPSPlayerState* FPSPlayerState = GetPlayerState<AFPSPlayerState>();
	const UFPSLoadoutComponent* Loadout = FPSPlayerState ? FPSPlayerState->GetLoadoutComponent() : nullptr;
	const TArray<FFPSShopItem>& Stock = Shop->GetStock();
	for (int32 Index = 0; Index < Stock.Num(); ++Index)
	{
		const FFPSShopItem& Item = Stock[Index];
		const UFPSRunUpgradeDefinition* Augment = Item.Augment;
		if (!Augment)
			continue;
		ImGui::PushID(Index);

		const int32 Owned = Loadout ? Loadout->GetUpgradeStacks(Augment) : 0;
		FPSDebugHud::DrawAugmentHeader(*Augment, Owned);

		const bool bMaxed = Owned >= Augment->MaxStacks;
		const bool bAffordable = Wallet + KINDA_SMALL_NUMBER >= static_cast<float>(Item.Price);
		const FString ButtonLabel = Item.bSold ? FString(TEXT("Sold"))
			: bMaxed ? FString(TEXT("Maxed"))
			: FString::Printf(TEXT("Buy - %d ETF"), Item.Price);
		ImGui::BeginDisabled(Item.bSold || bMaxed || !bAffordable);
		if (ImGui::Button(TCHAR_TO_UTF8(*ButtonLabel), ImVec2(-FLT_MIN, 0.f)))
			Shop->Server_Buy(Index);   // the server re-checks everything (terminal, price, stacks)
		ImGui::EndDisabled();

		ImGui::Separator();
		ImGui::PopID();
	}

	if (ImGui::Button("Close", ImVec2(-FLT_MIN, 0.f)))
		bShopDismissed = true;   // back to the game; reopens on the next visit to a terminal
}

// ---------- fps.Debug.Event ----------

void AFPSPlayerController::DrawDebugRoomEvent(UFPSAbilitySystemComponent& ASC)
{
	AFPSRoomEvent* Event = FindNearbyEvent();
	if (!Event)
		return;

	ImGui::TextUnformatted(TCHAR_TO_UTF8(*Event->GetDisplayName().ToString()));
	ImGui::Separator();

	// The event draws its own content; its actions come back through our RPC (weak: the room may unload).
	const TWeakObjectPtr<AFPSRoomEvent> WeakEvent(Event);
	Event->DrawEventWindow(*this, [this, WeakEvent](int32 Action, int32 Value)
	{
		if (AFPSRoomEvent* TargetEvent = WeakEvent.Get())
			Server_RoomEventAction(TargetEvent, Action, Value);
	});

	ImGui::Separator();
	if (ImGui::Button("Close", ImVec2(-FLT_MIN, 0.f)))
		bEventDismissed = true;   // back to the game; reopens on the next visit
}

#endif // !UE_BUILD_SHIPPING && !IMGUI_DISABLE

