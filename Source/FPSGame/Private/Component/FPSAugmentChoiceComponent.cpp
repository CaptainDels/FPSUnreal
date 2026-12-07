#include "Component/FPSAugmentChoiceComponent.h"
#include "Component/FPSLoadoutComponent.h"   // UFPSLoadoutComponent::AddUpgrade
#include "Data/FPSRunUpgradeDefinition.h"    // UFPSRunUpgradeDefinition (replicated references)
#include "Net/UnrealNetwork.h"               // DOREPLIFETIME, DOREPLIFETIME_CONDITION
#include "Player/FPSPlayerState.h"           // AFPSPlayerState::GetLoadoutComponent

UFPSAugmentChoiceComponent::UFPSAugmentChoiceComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UFPSAugmentChoiceComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UFPSAugmentChoiceComponent, Offers, COND_OwnerOnly);   // nobody else needs your cards
	DOREPLIFETIME(UFPSAugmentChoiceComponent, bChoicePending);
	DOREPLIFETIME(UFPSAugmentChoiceComponent, LastChosen);
}

void UFPSAugmentChoiceComponent::PresentOffers(const TArray<const UFPSRunUpgradeDefinition*>& NewOffers)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
		return;
	Offers.Reset();
	for (const UFPSRunUpgradeDefinition* Offer : NewOffers)
	{
		if (Offer)
			Offers.Add(Offer);
	}
	bChoicePending = !Offers.IsEmpty();
}

void UFPSAugmentChoiceComponent::ClearOffers()
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
		return;
	const bool bWasPending = bChoicePending;
	Offers.Reset();
	bChoicePending = false;
	if (bWasPending)
		OnChoiceResolved.Broadcast();
}

void UFPSAugmentChoiceComponent::Server_ChooseAugment_Implementation(int32 OfferIndex)
{
	if (!bChoicePending || !Offers.IsValidIndex(OfferIndex))
		return;   // second click, or a stale / forged index

	const UFPSRunUpgradeDefinition* Chosen = Offers[OfferIndex];
	const AFPSPlayerState* FPSPlayerState = GetOwner<AFPSPlayerState>();
	if (UFPSLoadoutComponent* Loadout = FPSPlayerState ? FPSPlayerState->GetLoadoutComponent() : nullptr)
		Loadout->AddUpgrade(Chosen);   // stats, abilities, weapon spec: everything AddUpgrade already does

	LastChosen = Chosen;
	Offers.Reset();
	bChoicePending = false;
	OnChoiceResolved.Broadcast();
}
