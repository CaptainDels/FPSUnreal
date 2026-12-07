#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"     
#include "GameplayAbilitySpecHandle.h"     
#include "GameplayAbilitySpec.h"          
#include "GameplayTagContainer.h"       
#include "ScalableFloat.h"
#include "FPSGameplayAbility.generated.h"

class AFPSCharacterBase;
class IFPSCombatInterface;
class UAbilitySystemComponent;
class UFPSAbilitySystemComponent;
class UGameplayEffect;
struct FGameplayAbilityActorInfo;
struct FGameplayEventData;
struct FActiveGameplayEffectHandle;

/** How an ability reacts to its input tag. */
UENUM(BlueprintType)
enum class EFPSAbilityActivationPolicy : uint8
{
	/** Activates on press. Ends itself (or via a task); release is ignored. e.g. Jump, Reload, semi-auto fire. */
	OnInputTriggered,
	/** Activates on press, ends automatically on release. e.g. Sprint, Aim. */
	WhileInputActive,
	/** Activates on press and is re-activated every frame while the input is held (its cooldown sets the pace). e.g. automatic fire. */
	RepeatWhileHeld
};

UCLASS(Abstract)
class FPSGAME_API UFPSGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UFPSGameplayAbility();

	EFPSAbilityActivationPolicy GetActivationPolicy() const { return ActivationPolicy; }

	/** Avatar as the shared fighter base. Null if the avatar isn't one (e.g. a turret actor). */
	UFUNCTION(BlueprintCallable, Category = "FPS|Ability")
	AFPSCharacterBase* GetFPSCharacterBaseFromActorInfo() const;

	/** Avatar's combat interface (aim ray…). Works for any actor that implements it, character or not. */
	IFPSCombatInterface* GetCombatInterfaceFromActorInfo() const;

	/** ASC cast to our subclass. */
	UFUNCTION(BlueprintCallable, Category = "FPS|Ability")
	UFPSAbilitySystemComponent* GetFPSAbilitySystemComponentFromActorInfo() const;
	
	/** How many uses can be stored. 1 = classic cooldown. Override to add charges from items/attributes later. */
	virtual int32 GetMaxCharges() const { return MaxCharges; }
	
	/** Charges ready right now (max − recharging). For the HUD; valid once the ability is granted. */
	UFUNCTION(BlueprintCallable, Category = "FPS|Ability")
	int32 GetRemainingCharges() const;

protected:
	//~ UGameplayAbility interface
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
		FGameplayTagContainer* OptionalRelevantTags) const override;
	
	virtual bool CheckCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayTagContainer* OptionalRelevantTags) const override;

	virtual void PreActivate(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, FOnGameplayAbilityEnded::FDelegate* OnGameplayAbilityEndedDelegate,
		const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	virtual void InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) override;
	
	virtual const FGameplayTagContainer* GetCooldownTags() const override;
	
	virtual void ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) const override;
	
	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayTagContainer* OptionalRelevantTags) const override;
	
	virtual void ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) const override;
	
	virtual UGameplayEffect* GetCooldownGameplayEffect() const override;
	//~ End UGameplayAbility interface
	
	/** Seconds of cooldown for this activation. Default: CooldownDuration at the ability's level. */
	virtual float GetCooldownDurationSeconds(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo) const;

	/** Removes an effect this ability applied to its owner. Server only (5.8: clients may not remove effects; their
 *  predicted copy was already replaced by the server's, whose removal replicates). Always clears the handle. */
	void RemoveEffectFromOwner(const FGameplayAbilityActorInfo* ActorInfo, FActiveGameplayEffectHandle& EffectHandle) const;

	bool IsCostExempt(const FGameplayAbilityActorInfo* ActorInfo) const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS|Activation")
	EFPSAbilityActivationPolicy ActivationPolicy = EFPSAbilityActivationPolicy::OnInputTriggered;

	/** If any of these tags is ADDED to the owner while the ability runs, the ability is cancelled.
	 *  The ability also refuses to activate while any of them is present. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tags")
	FGameplayTagContainer CancelOnTagsAdded;
	
	/** Seconds (scales with ability level). 0 = no cooldown. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cooldowns")
	FScalableFloat CooldownDuration;
	
	/** Granted while on cooldown. Must be unique per ability, e.g. Cooldown.Movement.Dash. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cooldowns", meta = (Categories = "Cooldown"))
	FGameplayTagContainer CooldownTags;
	
	/** Uses stored before the ability goes on cooldown. Each use recharges CooldownDuration after the previous one. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cooldowns", meta = (ClampMin = "1", ClampMax = "10"))
	int32 MaxCharges = 1;
	
	/** While the owner has any of these, this ability's cost is neither checked nor paid (e.g. Status.InfiniteAmmo). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Costs")
	FGameplayTagContainer CostExemptTags;
	

private:
	/** Charges currently recharging = how many of our cooldown effects are active (tag count). */
	int32 GetUsedCharges(const UAbilitySystemComponent& ASC) const;
	
	/** Longest remaining time among our active cooldowns: a new charge recharges after them. */
	float GetChargeQueueSeconds(const UAbilitySystemComponent& ASC) const;
	
	void BindCancelOnTags(UAbilitySystemComponent* ASC);
	
	void UnbindCancelOnTags();
	
	void OnCancelTagCountChanged(const FGameplayTag Tag, int32 NewCount);
	
	/** Storage for GetCooldownTags(): the engine API returns a pointer, so the result must outlive the call. */
	mutable FGameplayTagContainer CombinedCooldownTags;
	
	TArray<TPair<FGameplayTag, FDelegateHandle>> CancelTagDelegateHandles;
	
	TWeakObjectPtr<UAbilitySystemComponent> BoundAbilitySystemComponent;
};
