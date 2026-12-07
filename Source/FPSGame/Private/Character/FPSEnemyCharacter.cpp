#include "Character/FPSEnemyCharacter.h"
#include "AbilitySystem/AttributeSets/FPSHealthSet.h"     
#include "AbilitySystem/AttributeSets/FPSMovementSet.h"   
#include "AbilitySystem/FPSAbilitySet.h"                  
#include "AbilitySystemComponent.h"                       
#include "AI/FPSAIController.h"                               
#include "Component/FPSAbilitySystemComponent.h"          
#include "Data/FPSEnemyDefinition.h"                     
#include "DrawDebugHelpers.h"                            
#include "GameplayEffectTypes.h"                         
#include "Helpers/FPSTeams.h"                            
#include "Net/UnrealNetwork.h"  
#include "Components/CapsuleComponent.h"
#include "Debug/ImGUIDebugSubSystem.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#ifndef IMGUI_DISABLE
THIRD_PARTY_INCLUDES_START
#include <imgui.h>
THIRD_PARTY_INCLUDES_END
#endif

AFPSEnemyCharacter::AFPSEnemyCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	AbilitySystemComponent = CreateDefaultSubobject<UFPSAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);

	// Sets created as subobjects of the ASC's owner are registered automatically.
	HealthSet   = CreateDefaultSubobject<UFPSHealthSet>(TEXT("HealthSet"));
	MovementSet = CreateDefaultSubobject<UFPSMovementSet>(TEXT("MovementSet"));

	TeamId = FPSTeams::Enemies;

	AIControllerClass = AFPSAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;          // spawned enemies need a brain too
}

void AFPSEnemyCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AFPSEnemyCharacter, EnemyDefinition, COND_InitialOnly);   // never changes after spawn
}

UFPSAbilitySystemComponent* AFPSEnemyCharacter::GetFPSAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

const FFPSAttackSpec* AFPSEnemyCharacter::GetAttackSpec(const FGameplayTag& AttackSlot, int32 RoundIndex) const
{
	return EnemyDefinition ? EnemyDefinition->FindAttack(AttackSlot) : nullptr;
}

void AFPSEnemyCharacter::SetEnemyDefinition(const UFPSEnemyDefinition* InDefinition)
{
	ensureMsgf(!HasActorBegunPlay(), TEXT("SetEnemyDefinition must be called before FinishSpawning"));
	EnemyDefinition = InDefinition;
}

void AFPSEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Owner and avatar are both this enemy, on every machine: no PlayerState, no possession order to wait for.
	AbilitySystemComponent->InitAbilityActorInfo(this, this);

	if (HasAuthority())
		GrantDefinition();   // init stats first, so the health set has real values before anything can hit it

	OnAbilitySystemInitialized();   // movement tags + (server) death binding

#if ENABLE_DRAW_DEBUG
	if (bShowDamageNumbers)
	{
		HealthChangedHandle = AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UFPSHealthSet::GetHealthAttribute())
			.AddUObject(this, &AFPSEnemyCharacter::OnHealthChanged);
	}
#endif
#if !UE_BUILD_SHIPPING && !defined(IMGUI_DISABLE)
	if (GetNetMode() != NM_DedicatedServer)
		RegisterHealthBar();   // a dedicated server has no screen
#endif
}

void AFPSEnemyCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UFPSHealthSet::GetHealthAttribute()).Remove(HealthChangedHandle);
#if !UE_BUILD_SHIPPING && !defined(IMGUI_DISABLE)
	if (UWorld* World = GetWorld())
	{
		if (UImGuiDebugSubsystem* Debug = World->GetSubsystem<UImGuiDebugSubsystem>())
			Debug->UnregisterPanels(this);
	}
#endif
	Super::EndPlay(EndPlayReason);
}

void AFPSEnemyCharacter::GrantDefinition()
{
	if (!EnemyDefinition)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s has no EnemyDefinition: no stats, no abilities."), *GetName());
		return;
	}

	for (const UFPSAbilitySet* AbilitySet : EnemyDefinition->AbilitySets)
	{
		if (AbilitySet)
			AbilitySet->GiveToAbilitySystem(AbilitySystemComponent, /*OutGrantedHandles=*/nullptr, /*SourceObject=*/this);
	}
}

void AFPSEnemyCharacter::OnHealthChanged(const FOnAttributeChangeData& ChangeData)
{
#if ENABLE_DRAW_DEBUG
	const float Delta = ChangeData.NewValue - ChangeData.OldValue;
	if (Delta < 0.f)
	{
		DrawDebugString(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 110.f),
			FString::Printf(TEXT("%.0f  (%.0f)"), ChangeData.NewValue, Delta), nullptr, FColor::Red, 1.f, true);
	}
#endif
}

void AFPSEnemyCharacter::RegisterHealthBar()
{
#if !UE_BUILD_SHIPPING && !defined(IMGUI_DISABLE)
	UImGuiDebugSubsystem* Debug = GetWorld() ? GetWorld()->GetSubsystem<UImGuiDebugSubsystem>() : nullptr;
	if (!Debug)
		return;
	// One panel per enemy: a shared name would make RegisterPanel replace another enemy's bar.
	const FName PanelName(*FString::Printf(TEXT("EnemyHealthBar_%u"), GetUniqueID()));
	// Capturing this is safe: the subsystem checks the weak Owner before calling either lambda.
	Debug->RegisterPanel(EFPSDebugWindow::WorldOverlay, PanelName, this,
		[this]() { DrawHealthBar(); },
		[this]() { return ShouldShowHealthBar(); });
#endif
}
bool AFPSEnemyCharacter::ShouldShowHealthBar() const
{
	// Health and MaxHealth replicate with the health set, so clients see the same values as the server.
	return HealthSet && !IsDead()
		&& HealthSet->GetHealth() < HealthSet->GetMaxHealth() - UE_KINDA_SMALL_NUMBER;
}
void AFPSEnemyCharacter::DrawHealthBar() const
{
#if !UE_BUILD_SHIPPING && !defined(IMGUI_DISABLE)
	const UWorld* World = GetWorld();
	const APlayerController* Viewer = World ? World->GetFirstPlayerController() : nullptr;
	if (!Viewer || !Viewer->IsLocalController())
		return;
	const FVector BarLocation = GetActorLocation()
		+ FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + HealthBarHeightOffset);
	FVector CameraLocation;
	FRotator CameraRotation;
	Viewer->GetPlayerViewPoint(CameraLocation, CameraRotation);
	if (FVector::DistSquared(CameraLocation, BarLocation) > FMath::Square(HealthBarMaxDistance))
		return;
	FVector2D ScreenCenter;
	if (!UImGuiDebugSubsystem::ProjectWorldToImGui(*Viewer, BarLocation, ScreenCenter))
		return;
	const float MaxHealth = HealthSet->GetMaxHealth();
	const float HealthFraction = MaxHealth > 0.f ? FMath::Clamp(HealthSet->GetHealth() / MaxHealth, 0.f, 1.f) : 0.f;
	constexpr float BarWidth = 80.f;
	constexpr float BarHeight = 8.f;
	constexpr float Border = 1.f;
	const ImVec2 BarMin(static_cast<float>(ScreenCenter.X) - BarWidth * 0.5f, static_cast<float>(ScreenCenter.Y) - BarHeight * 0.5f);
	const ImVec2 BarMax(BarMin.x + BarWidth, BarMin.y + BarHeight);
	const ImVec2 FillMax(BarMin.x + Border + (BarWidth - 2.f * Border) * HealthFraction, BarMax.y - Border);
	// Background list: drawn under every ImGui window (HUD, vote, shop), over the game.
	ImDrawList* DrawList = ImGui::GetBackgroundDrawList(ImGui::GetMainViewport());
	DrawList->AddRectFilled(BarMin, BarMax, IM_COL32(0, 0, 0, 170), 2.f);
	if (HealthFraction > 0.f)
		DrawList->AddRectFilled(ImVec2(BarMin.x + Border, BarMin.y + Border), FillMax, IM_COL32(220, 50, 40, 255), 2.f);
	DrawList->AddRect(BarMin, BarMax, IM_COL32(255, 255, 255, 90), 2.f);
#endif
}
