#include "Component/FPSShopComponent.h"
#include "AbilitySystem/FPSEconomy.h"        // FPSEconomy::TrySpendETF
#include "Component/FPSLoadoutComponent.h"   // AddUpgrade, GetUpgradeStacks
#include "Data/FPSRunUpgradeDefinition.h"    // UFPSRunUpgradeDefinition::MaxStacks
#include "GameFramework/Pawn.h"              // APawn::GetActorLocation
#include "Net/UnrealNetwork.h"               // DOREPLIFETIME_CONDITION
#include "Player/FPSPlayerState.h"           // GetLoadoutComponent, GetFPSAbilitySystemComponent, GetPawn
#include "Room/FPSShopTerminal.h"            // AFPSShopTerminal::FindNearby

UFPSShopComponent::UFPSShopComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UFPSShopComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UFPSShopComponent, Stock, COND_OwnerOnly);   // your shelf is yours
}

void UFPSShopComponent::SetStock(const TArray<FFPSShopItem>& NewStock)
{
	if (GetOwner() && GetOwner()->HasAuthority())
		Stock = NewStock;
}

void UFPSShopComponent::Server_Buy_Implementation(int32 ItemIndex)
{
	if (!Stock.IsValidIndex(ItemIndex) || Stock[ItemIndex].bSold || !Stock[ItemIndex].Augment)
		return;

	AFPSPlayerState* FPSPlayerState = GetOwner<AFPSPlayerState>();
	const APawn* Pawn = FPSPlayerState ? FPSPlayerState->GetPawn() : nullptr;
	if (!Pawn || !AFPSShopTerminal::FindNearby(GetWorld(), Pawn->GetActorLocation()))
		return;   // the server checks too: no buying from across the room

	UFPSLoadoutComponent* Loadout = FPSPlayerState->GetLoadoutComponent();
	const UFPSRunUpgradeDefinition* Augment = Stock[ItemIndex].Augment;
	if (!Loadout || Loadout->GetUpgradeStacks(Augment) >= Augment->MaxStacks)
		return;   // maxed since the stock was rolled (an augment picked meanwhile)

	if (!FPSEconomy::TrySpendETF(FPSPlayerState->GetFPSAbilitySystemComponent(), static_cast<float>(Stock[ItemIndex].Price)))
		return;

	Loadout->AddUpgrade(Augment);
	Stock[ItemIndex].bSold = true;
}
