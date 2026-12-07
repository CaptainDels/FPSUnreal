#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"       // UDataAsset: base class
#include "GameplayTagContainer.h"   // FGameplayTag: by-value UPROPERTY
#include "FPSInputConfig.generated.h"

class UInputAction;

/** One Enhanced Input action routed to an ability input slot. */
USTRUCT(BlueprintType)
struct FFPSInputAction
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly)
	TObjectPtr<const UInputAction> InputAction = nullptr;

	UPROPERTY(EditDefaultsOnly, meta = (Categories = "InputTag"))
	FGameplayTag InputTag;
};

/** Which input actions drive abilities, and through which InputTag slot.
 *  Move and Look are not here: they are continuous inputs, not abilities. */
UCLASS(BlueprintType, Const)
class FPSGAME_API UFPSInputConfig : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category = "Input", meta = (TitleProperty = "InputTag"))
	TArray<FFPSInputAction> AbilityInputActions;
};
