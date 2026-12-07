#include "Player/FPSPlayerState.h"
#include "Component/FPSLoadoutComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/AttributeSets/FPSEconomySet.h"
#include "Component/FPSAbilitySystemComponent.h"
#include "AbilitySystem/AttributeSets/FPSHealthSet.h"
#include "AbilitySystem/AttributeSets/FPSMovementSet.h"
#include "AbilitySystem/AttributeSets/FPSWeaponSet.h"
#include "Component/FPSAugmentChoiceComponent.h"
#include "AbilitySystem/AttributeSets/FPSEnergySet.h"
#include "Data/FPSClassDefinition.h"   // UFPSClassDefinition (replicated object reference)
#include "Component/FPSShopComponent.h"
#include "Net/UnrealNetwork.h" 


AFPSPlayerState::AFPSPlayerState()
{
	FPSAbilitySystemComponent = CreateDefaultSubobject<UFPSAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	FPSAbilitySystemComponent->SetIsReplicated(true);
	FPSAbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);
	HealthSet = CreateDefaultSubobject<UFPSHealthSet>(FName("HealthSet"));
	MovementSet = CreateDefaultSubobject<UFPSMovementSet>(FName("MovementSet"));
	WeaponSet = CreateDefaultSubobject<UFPSWeaponSet>(TEXT("WeaponSet"));
	EnergySet = CreateDefaultSubobject<UFPSEnergySet>(TEXT("EnergySet"));
	LoadoutComponent = CreateDefaultSubobject<UFPSLoadoutComponent>(FName("LoadoutComponent"));
	AugmentChoiceComponent = CreateDefaultSubobject<UFPSAugmentChoiceComponent>(TEXT("AugmentChoiceComponent"));
	EconomySet = CreateDefaultSubobject<UFPSEconomySet>(TEXT("EconomySet"));
	ShopComponent = CreateDefaultSubobject<UFPSShopComponent>(TEXT("ShopComponent"));

	SetNetUpdateFrequency(100.f);
}

UAbilitySystemComponent* AFPSPlayerState::GetAbilitySystemComponent() const
{
	return FPSAbilitySystemComponent;
}

void AFPSPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPSPlayerState, SelectedClass);
}
void AFPSPlayerState::SetSelectedClass(const UFPSClassDefinition* InClass)
{
	if (HasAuthority())
		SelectedClass = InClass;
}
void AFPSPlayerState::CopyProperties(APlayerState* NewPlayerState)
{
	Super::CopyProperties(NewPlayerState);   // name, score, unique id…
	if (AFPSPlayerState* NewFPSState = Cast<AFPSPlayerState>(NewPlayerState))
		NewFPSState->SelectedClass = SelectedClass;
}
