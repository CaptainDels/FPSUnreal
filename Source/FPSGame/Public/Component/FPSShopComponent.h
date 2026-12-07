#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"   // UActorComponent: base class
#include "FPSShopComponent.generated.h"

class FLifetimeProperty;
class UFPSRunUpgradeDefinition;

/** One augment for sale in this player's shop. */
USTRUCT(BlueprintType)
struct FPSGAME_API FFPSShopItem
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	TObjectPtr<const UFPSRunUpgradeDefinition> Augment;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 Price = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	bool bSold = false;
};

/** On the PlayerState: this player's stock while they are in a shop room (rolled from their class pools).
 *  Replicated to the owner only; purchases are validated by the server. */
UCLASS(ClassGroup = (FPS), meta = (BlueprintSpawnableComponent))
class FPSGAME_API UFPSShopComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSShopComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server: the stock for this shop room (empty = no shop). */
	void SetStock(const TArray<FFPSShopItem>& NewStock);

	/** Owning client → server: buy item ItemIndex. Needs to stand at a terminal, enough ETF, not sold, not maxed. */
	UFUNCTION(Server, Reliable)
	void Server_Buy(int32 ItemIndex);

	const TArray<FFPSShopItem>& GetStock() const { return Stock; }
	bool HasStock() const { return !Stock.IsEmpty(); }

private:
	UPROPERTY(Replicated)
	TArray<FFPSShopItem> Stock;
};
