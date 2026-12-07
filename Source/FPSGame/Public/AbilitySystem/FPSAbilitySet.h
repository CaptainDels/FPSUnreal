#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"               // UPrimaryDataAsset: base class
#include "GameplayTagContainer.h"           // FGameplayTag: by-value UPROPERTY member
#include "GameplayAbilitySpecHandle.h"      // FGameplayAbilitySpecHandle: by-value UPROPERTY array element
#include "ActiveGameplayEffectHandle.h"     // FActiveGameplayEffectHandle: by-value UPROPERTY array element
#include "Templates/SubclassOf.h"           // TSubclassOf (not part of CoreMinimal)
#include "FPSAbilitySet.generated.h"

class UObject;
class UGameplayEffect;
class UFPSGameplayAbility;
class UFPSAbilitySystemComponent;

/** One ability to grant, and the input tag that activates it. */
USTRUCT(BlueprintType)
struct FFPSAbilitySet_GameplayAbility
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UFPSGameplayAbility> Ability = nullptr;

	UPROPERTY(EditDefaultsOnly)
	int32 AbilityLevel = 1;

	UPROPERTY(EditDefaultsOnly, meta = (Categories = "InputTag"))
	FGameplayTag InputTag;
};

/** One gameplay effect to apply when the set is granted (e.g. GE_InitAttributes). */
USTRUCT(BlueprintType)
struct FFPSAbilitySet_GameplayEffect
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> GameplayEffect = nullptr;

	UPROPERTY(EditDefaultsOnly)
	float EffectLevel = 1.f;
};

/** Receipt of what a set granted, so it can be taken back later. */
USTRUCT()
struct FFPSAbilitySet_GrantedHandles
{
	GENERATED_BODY()

	void AddAbilitySpecHandle(const FGameplayAbilitySpecHandle& Handle);
	void AddGameplayEffectHandle(const FActiveGameplayEffectHandle& Handle);
	void TakeFromAbilitySystem(UFPSAbilitySystemComponent* ASC);
	const TArray<FGameplayAbilitySpecHandle>& GetAbilitySpecHandles() const { return AbilitySpecHandles; }


private:
	UPROPERTY()
	TArray<FGameplayAbilitySpecHandle> AbilitySpecHandles;

	UPROPERTY()
	TArray<FActiveGameplayEffectHandle> GameplayEffectHandles;
};

/** A bundle of abilities + effects: used for classes, weapon parts, enemies and items. */
UCLASS(BlueprintType, Const)
class FPSGAME_API UFPSAbilitySet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Server only. Grants every ability/effect of this set and records the handles in OutGrantedHandles (may be null). */
	void GiveToAbilitySystem(UFPSAbilitySystemComponent* ASC, FFPSAbilitySet_GrantedHandles* OutGrantedHandles, UObject* SourceObject = nullptr) const;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Gameplay Abilities", meta = (TitleProperty = Ability))
	TArray<FFPSAbilitySet_GameplayAbility> GrantedGameplayAbilities;

	UPROPERTY(EditDefaultsOnly, Category = "Gameplay Effects", meta = (TitleProperty = GameplayEffect))
	TArray<FFPSAbilitySet_GameplayEffect> GrantedGameplayEffects;
};
