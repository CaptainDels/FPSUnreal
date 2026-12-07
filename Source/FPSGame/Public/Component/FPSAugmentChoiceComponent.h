#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"   // UActorComponent: base class
#include "FPSAugmentChoiceComponent.generated.h"

class FLifetimeProperty;
class UFPSRunUpgradeDefinition;

DECLARE_MULTICAST_DELEGATE(FFPSOnAugmentChoiceResolved);

/** On the PlayerState: the augments offered to this player after a challenge, and their pick.
 *  The offers replicate to the owner only; "a choice is pending" replicates to everyone (who the team waits for). */
UCLASS(ClassGroup = (FPS), meta = (BlueprintSpawnableComponent))
class FPSGAME_API UFPSAugmentChoiceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSAugmentChoiceComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server: this player's offers. A choice is pending until they pick (empty = nothing to choose). */
	void PresentOffers(const TArray<const UFPSRunUpgradeDefinition*>& NewOffers);

	/** Server: drops the pending choice without granting anything (debug skip). */
	void ClearOffers();

	/** Owning client → server: take offer OfferIndex. Ignored if nothing is pending (double click, stale UI). */
	UFUNCTION(Server, Reliable)
	void Server_ChooseAugment(int32 OfferIndex);

	bool IsChoicePending() const { return bChoicePending; }

	/** Owner and server only (empty on other clients). */
	const TArray<TObjectPtr<const UFPSRunUpgradeDefinition>>& GetOffers() const { return Offers; }

	/** The last augment this player picked (everyone sees it). */
	const UFPSRunUpgradeDefinition* GetLastChosen() const { return LastChosen; }

	/** Server: the pending choice resolved (picked or cleared). */
	FFPSOnAugmentChoiceResolved OnChoiceResolved;

private:
	UPROPERTY(Replicated)
	TArray<TObjectPtr<const UFPSRunUpgradeDefinition>> Offers;

	UPROPERTY(Replicated)
	bool bChoicePending = false;

	UPROPERTY(Replicated)
	TObjectPtr<const UFPSRunUpgradeDefinition> LastChosen;
};
