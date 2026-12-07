#include "Component/FPSAugmentRewardComponent.h"
#include "Component/FPSAugmentChoiceComponent.h"   // PresentOffers, IsChoicePending, OnChoiceResolved, ClearOffers
#include "Component/FPSLoadoutComponent.h"         // GetClassDefinition, GetUpgradeStacks
#include "Data/FPSAugmentPool.h"                   // UFPSAugmentPool::Entries
#include "Data/FPSClassDefinition.h"               // UFPSClassDefinition::AugmentPools
#include "Engine/World.h"                          // GetGameState, GetTimerManager
#include "GameFramework/GameStateBase.h"           // AGameStateBase::PlayerArray
#include "GameFramework/PlayerState.h"             // APlayerState
#include "Component/FPSShopComponent.h"
#include "Player/FPSPlayerState.h"                 // GetLoadoutComponent, GetAugmentChoiceComponent
#include "TimerManager.h"                          // FTimerManager

float FFPSRarityWeights::Get(EFPSAugmentRarity Rarity) const
{
	switch (Rarity)
	{
	case EFPSAugmentRarity::Common:    return Common;
	case EFPSAugmentRarity::Rare:      return Rare;
	case EFPSAugmentRarity::Epic:      return Epic;
	case EFPSAugmentRarity::Legendary: return Legendary;
	default:                           return 0.f;
	}
}

UFPSAugmentRewardComponent::UFPSAugmentRewardComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(false);   // the GameMode only exists on the server

	EliteRarityWeights.Common = 30.f;
	EliteRarityWeights.Rare = 40.f;
	EliteRarityWeights.Epic = 22.f;
	EliteRarityWeights.Legendary = 8.f;
}

void UFPSAugmentRewardComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindAll();
	Super::EndPlay(EndPlayReason);
}

bool UFPSAugmentRewardComponent::StartRewards(bool bElite)
{
	UnbindAll();
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!GameState)
		return false;

	for (const TObjectPtr<APlayerState>& PlayerState : GameState->PlayerArray)
	{
		const AFPSPlayerState* FPSPlayerState = Cast<AFPSPlayerState>(PlayerState.Get());
		UFPSAugmentChoiceComponent* Choice = FPSPlayerState ? FPSPlayerState->GetAugmentChoiceComponent() : nullptr;
		if (!Choice)
			continue;
		
		TArray<const UFPSRunUpgradeDefinition*> Offers;
		RollAugments(*FPSPlayerState, bElite, OfferCount, Offers);
		Choice->PresentOffers(Offers);
		Choice->PresentOffers(Offers);
		if (Choice->IsChoicePending())
		{
			const FDelegateHandle Handle = Choice->OnChoiceResolved.AddUObject(this, &UFPSAugmentRewardComponent::CheckAllChosen);
			PendingChoices.Emplace(Choice, Handle);
		}
	}

	if (PendingChoices.IsEmpty())
		return false;   // every pool exhausted (or no pools): nothing to wait for

	bWaiting = true;
	GetWorld()->GetTimerManager().SetTimer(WatchdogTimer, this, &UFPSAugmentRewardComponent::CheckAllChosen, 1.f, /*bLoop=*/true);
	return true;
}

void UFPSAugmentRewardComponent::CancelRewards()
{
	TArray<TWeakObjectPtr<UFPSAugmentChoiceComponent>> ToClear;
	for (const TPair<TWeakObjectPtr<UFPSAugmentChoiceComponent>, FDelegateHandle>& Pending : PendingChoices)
		ToClear.Add(Pending.Key);
	UnbindAll();   // first: clearing broadcasts OnChoiceResolved, which must not reach us any more
	for (const TWeakObjectPtr<UFPSAugmentChoiceComponent>& Choice : ToClear)
	{
		if (Choice.IsValid())
			Choice->ClearOffers();
	}
}

void UFPSAugmentRewardComponent::CheckAllChosen()
{
	if (!bWaiting)
		return;
	for (const TPair<TWeakObjectPtr<UFPSAugmentChoiceComponent>, FDelegateHandle>& Pending : PendingChoices)
	{
		if (Pending.Key.IsValid() && Pending.Key->IsChoicePending())
			return;   // still choosing (a player who left has no component any more: not waited for)
	}
	UnbindAll();
	OnRewardsFinished.Broadcast();
}

void UFPSAugmentRewardComponent::UnbindAll()
{
	for (const TPair<TWeakObjectPtr<UFPSAugmentChoiceComponent>, FDelegateHandle>& Pending : PendingChoices)
	{
		if (Pending.Key.IsValid())
			Pending.Key->OnChoiceResolved.Remove(Pending.Value);
	}
	PendingChoices.Reset();
	bWaiting = false;
	if (const UWorld* World = GetWorld())
		World->GetTimerManager().ClearTimer(WatchdogTimer);
}

void UFPSAugmentRewardComponent::RollAugments(const AFPSPlayerState& PlayerState, bool bElite, int32 Count,
	TArray<const UFPSRunUpgradeDefinition*>& OutAugments) const
{
	OutAugments.Reset();
	const UFPSLoadoutComponent* Loadout = PlayerState.GetLoadoutComponent();
	const UFPSClassDefinition* ClassDefinition = Loadout ? Loadout->GetClassDefinition() : nullptr;
	if (!ClassDefinition)
		return;

	// 1. Candidates: the class's pools merged (highest weight wins), minus what this player already has at max stacks.
	TMap<const UFPSRunUpgradeDefinition*, float> Candidates;
	for (const TObjectPtr<const UFPSAugmentPool>& Pool : ClassDefinition->AugmentPools)
	{
		if (!Pool)
			continue;
		for (const FFPSAugmentPoolEntry& Entry : Pool->Entries)
		{
			const UFPSRunUpgradeDefinition* Augment = Entry.Augment;
			if (!Augment || Entry.Weight <= 0.f || Loadout->GetUpgradeStacks(Augment) >= Augment->MaxStacks)
				continue;
			float& Weight = Candidates.FindOrAdd(Augment, 0.f);
			Weight = FMath::Max(Weight, Entry.Weight);
		}
	}

	const FFPSRarityWeights& RarityWeights = bElite ? EliteRarityWeights : NormalRarityWeights;
	constexpr int32 NumRarities = static_cast<int32>(EFPSAugmentRarity::Count);

	while (OutAugments.Num() < Count && !Candidates.IsEmpty())
	{
		// 2. A rarity, only among those that still have a candidate.
		float RarityWeight[NumRarities] = {};
		bool bRarityPresent[NumRarities] = {};
		float RarityTotal = 0.f;
		for (const TPair<const UFPSRunUpgradeDefinition*, float>& Candidate : Candidates)
		{
			const int32 RarityIndex = static_cast<int32>(Candidate.Key->Rarity);
			if (RarityIndex < 0 || RarityIndex >= NumRarities || bRarityPresent[RarityIndex])
				continue;
			bRarityPresent[RarityIndex] = true;
			RarityWeight[RarityIndex] = RarityWeights.Get(Candidate.Key->Rarity);
			RarityTotal += RarityWeight[RarityIndex];
		}

		int32 RolledRarity = INDEX_NONE;   // stays INDEX_NONE if every remaining rarity has weight 0: any rarity then
		if (RarityTotal > 0.f)
		{
			float RarityRoll = FMath::FRandRange(0.f, RarityTotal);
			for (int32 Index = 0; Index < NumRarities; ++Index)
			{
				if (RarityWeight[Index] <= 0.f)
					continue;
				RolledRarity = Index;
				RarityRoll -= RarityWeight[Index];
				if (RarityRoll <= 0.f)
					break;
			}
		}

		// 3. An augment of that rarity, by its pool weight.
		const auto Matches = [RolledRarity](const UFPSRunUpgradeDefinition* Augment)
		{
			return RolledRarity == INDEX_NONE || static_cast<int32>(Augment->Rarity) == RolledRarity;
		};
		float AugmentTotal = 0.f;
		for (const TPair<const UFPSRunUpgradeDefinition*, float>& Candidate : Candidates)
		{
			if (Matches(Candidate.Key))
				AugmentTotal += Candidate.Value;
		}

		const UFPSRunUpgradeDefinition* Picked = nullptr;
		float AugmentRoll = FMath::FRandRange(0.f, AugmentTotal);
		for (const TPair<const UFPSRunUpgradeDefinition*, float>& Candidate : Candidates)
		{
			if (!Matches(Candidate.Key))
				continue;
			Picked = Candidate.Key;
			AugmentRoll -= Candidate.Value;
			if (AugmentRoll <= 0.f)
				break;
		}
		if (!Picked)
			break;

		OutAugments.Add(Picked);
		Candidates.Remove(Picked);   // all different (3 offers, or a shop shelf)
	}
}

int32 FFPSRarityPrices::Get(EFPSAugmentRarity Rarity) const
{
	switch (Rarity)
	{
	case EFPSAugmentRarity::Common:    return Common;
	case EFPSAugmentRarity::Rare:      return Rare;
	case EFPSAugmentRarity::Epic:      return Epic;
	case EFPSAugmentRarity::Legendary: return Legendary;
	default:                           return Common;
	}
}
void UFPSAugmentRewardComponent::OpenShops()
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!GameState)
		return;
	for (const TObjectPtr<APlayerState>& TeamPlayerState : GameState->PlayerArray)
	{
		const AFPSPlayerState* FPSPlayerState = Cast<AFPSPlayerState>(TeamPlayerState.Get());
		UFPSShopComponent* Shop = FPSPlayerState ? FPSPlayerState->GetShopComponent() : nullptr;
		if (!Shop)
			continue;
		TArray<const UFPSRunUpgradeDefinition*> Augments;
		RollAugments(*FPSPlayerState, /*bElite=*/false, ShopItemCount, Augments);
		TArray<FFPSShopItem> Stock;
		for (const UFPSRunUpgradeDefinition* Augment : Augments)
		{
			FFPSShopItem& Item = Stock.AddDefaulted_GetRef();
			Item.Augment = Augment;
			Item.Price = ShopPrices.Get(Augment->Rarity);
		}
		Shop->SetStock(Stock);
	}
}
void UFPSAugmentRewardComponent::CloseShops()
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!GameState)
		return;
	for (const TObjectPtr<APlayerState>& TeamPlayerState : GameState->PlayerArray)
	{
		const AFPSPlayerState* FPSPlayerState = Cast<AFPSPlayerState>(TeamPlayerState.Get());
		if (UFPSShopComponent* Shop = FPSPlayerState ? FPSPlayerState->GetShopComponent() : nullptr)
			Shop->SetStock(TArray<FFPSShopItem>());
	}
}
