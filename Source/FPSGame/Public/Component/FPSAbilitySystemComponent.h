#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"   // UAbilitySystemComponent: base class
#include "GameplayTagContainer.h"     // FGameplayTagContainer: by-value member
#include "FPSAbilitySystemComponent.generated.h"

struct FGameplayTag;

UCLASS()
class FPSGAME_API UFPSAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	UFPSAbilitySystemComponent();
	
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Called by the PlayerController when an input mapped to InputTag is pressed / released. */
	void AbilityInputTagPressed(const FGameplayTag& InputTag);
	void AbilityInputTagReleased(const FGameplayTag& InputTag);

	/** Called every frame by the local PlayerController: re-activates RepeatWhileHeld abilities whose input is held. */
	void ProcessHeldAbilityInput();

private:
	/** Input tags currently held down (local machine only; input never exists on the server for a remote player). */
	FGameplayTagContainer HeldInputTags;
};
