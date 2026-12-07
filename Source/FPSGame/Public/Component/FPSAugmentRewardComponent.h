#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"     // UActorComponent: base class
#include "Data/FPSRunUpgradeDefinition.h"  // EFPSAugmentRarity
#include "Engine/EngineTypes.h"            // EEndPlayReason
#include "Engine/TimerHandle.h"            // FTimerHandle: by-value member
#include "FPSAugmentRewardComponent.generated.h"

class AFPSPlayerState;
class UFPSAugmentChoiceComponent;

DECLARE_MULTICAST_DELEGATE(FFPSOnRewardsFinished);

/** Relative chance of each rarity for one offer slot. */
USTRUCT()
struct FPSGAME_API FFPSRarityWeights
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Rarity", meta = (ClampMin = "0"))
	float Common = 60.f;

	UPROPERTY(EditAnywhere, Category = "Rarity", meta = (ClampMin = "0"))
	float Rare = 30.f;

	UPROPERTY(EditAnywhere, Category = "Rarity", meta = (ClampMin = "0"))
	float Epic = 9.f;

	UPROPERTY(EditAnywhere, Category = "Rarity", meta = (ClampMin = "0"))
	float Legendary = 1.f;

	float Get(EFPSAugmentRarity Rarity) const;
};

/** Shop price of an augment, by rarity (ETF). */
USTRUCT()
struct FPSGAME_API FFPSRarityPrices
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Price", meta = (ClampMin = "0"))
	int32 Common = 50;
	UPROPERTY(EditAnywhere, Category = "Price", meta = (ClampMin = "0"))
	int32 Rare = 100;
	UPROPERTY(EditAnywhere, Category = "Price", meta = (ClampMin = "0"))
	int32 Epic = 175;
	UPROPERTY(EditAnywhere, Category = "Price", meta = (ClampMin = "0"))
	int32 Legendary = 300;
	int32 Get(EFPSAugmentRarity Rarity) const;
};

/** Server only, on the GameMode. After a challenge: rolls each player's offers from their class's augment pools
 *  (never an augment they already have at max stacks), then waits until every player has picked. */
UCLASS(ClassGroup = (FPS), meta = (BlueprintSpawnableComponent))
class FPSGAME_API UFPSAugmentRewardComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSAugmentRewardComponent();

	/** Server: offers to every player. False = nobody has anything to choose (carry on at once, no event). */
	bool StartRewards(bool bElite);

	/** Server: drops every pending choice without OnRewardsFinished (debug skip). */
	void CancelRewards();

	bool IsWaitingForChoices() const { return bWaiting; }
	
	/** Server: fills every player's shop with ShopItemCount augments from their class pools, priced by rarity. */
	void OpenShops();
	/** Server: empties every player's shop (the shop room is left). */
	void CloseShops();

	/** Server: every player picked (or left). */
	FFPSOnRewardsFinished OnRewardsFinished;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditAnywhere, Category = "Rewards", meta = (ClampMin = "1"))
	int32 OfferCount = 3;

	UPROPERTY(EditAnywhere, Category = "Rewards")
	FFPSRarityWeights NormalRarityWeights;

	/** Elite rooms: better odds. */
	UPROPERTY(EditAnywhere, Category = "Rewards")
	FFPSRarityWeights EliteRarityWeights;
	
	UPROPERTY(EditAnywhere, Category = "Shop", meta = (ClampMin = "1"))
	int32 ShopItemCount = 4;

	UPROPERTY(EditAnywhere, Category = "Shop")
	FFPSRarityPrices ShopPrices;


private:
	
	void CheckAllChosen();
	void UnbindAll();
	
	/** Up to Count different augments for this player (class pools, nothing maxed, rarity first). */
	void RollAugments(const AFPSPlayerState& PlayerState, bool bElite, int32 Count, TArray<const UFPSRunUpgradeDefinition*>& OutAugments) const;


	bool bWaiting = false;

	/** The players we wait for, with the handle of our binding on each. */
	TArray<TPair<TWeakObjectPtr<UFPSAugmentChoiceComponent>, FDelegateHandle>> PendingChoices;

	/** Re-checks while waiting: a player who leaves never resolves their choice. */
	FTimerHandle WatchdogTimer;
};
