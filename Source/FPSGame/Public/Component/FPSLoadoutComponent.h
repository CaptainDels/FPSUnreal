#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"             // UActorComponent: base class
#include "AbilitySystem/FPSAbilitySet.h"           // FFPSAbilitySet_GrantedHandles: by-value members
#include "AbilitySystem/Attack/FPSAttackTypes.h"   // FFPSAttackSpec: by-value member
#include "Engine/EngineTypes.h"                    // EEndPlayReason
#include "FPSLoadoutComponent.generated.h"

class UFPSAbilitySystemComponent;
class UFPSClassDefinition;
class UFPSRunUpgradeDefinition;
class UFPSWeaponDefinition;
class UFPSWeaponModifierDefinition;
class FLifetimeProperty;
struct FOnAttributeChangeData;

DECLARE_MULTICAST_DELEGATE_OneParam(FFPSOnClassDefinitionChanged, const UFPSClassDefinition* /*NewClassDefinition*/);
DECLARE_MULTICAST_DELEGATE(FFPSOnUpgradesChanged);

/** One owned upgrade (weapon modifier or item). This is what replicates. */
USTRUCT(BlueprintType)
struct FFPSUpgradeEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Upgrade")
	TObjectPtr<const UFPSRunUpgradeDefinition> Definition;

	UPROPERTY(BlueprintReadOnly, Category = "Upgrade")
	int32 StackCount = 0;
};

/** Lives on the PlayerState. Owns the run: the class, its weapon, and every upgrade picked up,
 *  with one grant receipt per source so each can be taken back exactly. */
UCLASS(ClassGroup = (FPS), meta = (BlueprintSpawnableComponent))
class FPSGAME_API UFPSLoadoutComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSLoadoutComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ---------- Class and weapon ----------

	/** Server only. Revokes the previous class's grants, then grants the new class's. */
	void SetClassDefinition(const UFPSClassDefinition* NewClassDefinition);

	const UFPSClassDefinition* GetClassDefinition() const { return ClassDefinition; }
	const UFPSWeaponDefinition* GetWeaponDefinition() const;

	/** Fires on the server when set, and on clients when the value replicates. For UI. */
	FFPSOnClassDefinitionChanged OnClassDefinitionChanged;

	/** Server: back to the run's starting state for this class: removes Status.* and Cooldown.* effects,
	 *  clears Status.Dead and re-grants the class. Upgrades are kept. */
	void ResetForRespawn();

	/** The weapon's attack for one magazine round (weapon + upgrades + that round's type). INDEX_NONE or a basic
	 *  round = weapon + upgrades. Valid on server and owning client; null if the class has no weapon. */
	const FFPSAttackSpec* GetResolvedAttackSpec(int32 RoundIndex = INDEX_NONE) const;

	// ---------- Run upgrades (weapon modifiers + items) ----------

	/** Server. Adds one stack (or the first). Returns false if already at MaxStacks (the pickup should stay). */
	bool AddUpgrade(const UFPSRunUpgradeDefinition* Upgrade);

	/** Server. Removes the upgrade with all its stacks, effects and abilities. */
	void RemoveUpgrade(const UFPSRunUpgradeDefinition* Upgrade);

	const TArray<FFPSUpgradeEntry>& GetUpgrades() const { return Upgrades; }
	int32 GetUpgradeStacks(const UFPSRunUpgradeDefinition* Upgrade) const;

	/** Fires on the server when changed, and on clients when the list replicates. For UI. */
	FFPSOnUpgradesChanged OnUpgradesChanged;
	
	// ---------- Magazine rounds (special ammo per round) ----------
	
	/** Server: type given to every round loaded from now on (set at each reload by e.g. the random shells passive). Null = basic. */
	void SetIncomingRoundType(const UFPSWeaponModifierDefinition* RoundType) { IncomingRoundType = RoundType; }
	
	const UFPSWeaponModifierDefinition* GetIncomingRoundType() const { return IncomingRoundType; }
	
	/** Type of the round at RoundIndex (0 = loaded last; the next to fire is Ammo - 1). Null = basic. */
	const UFPSWeaponModifierDefinition* GetRoundType(int32 RoundIndex) const;
	

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void OnRep_ClassDefinition();

	UFUNCTION()
	void OnRep_Upgrades();

	UFPSAbilitySystemComponent* GetFPSAbilitySystemComponent() const;
	void GrantClass();
	void RevokeClass();

	/** Rebuilds ResolvedAttackSpec from the weapon + the weapon-modifier entries. Runs on every machine. */
	void RebuildAttackSpec();

	/** Server: applies one stack's stat effects into the upgrade's receipt. */
	void ApplyUpgradeStack(const UFPSRunUpgradeDefinition& Upgrade, FFPSAbilitySet_GrantedHandles& Receipt);

	/** Server: sets the level of every ability in the receipt (level = stack count). */
	void SetUpgradeAbilityLevel(const FFPSAbilitySet_GrantedHandles& Receipt, int32 Level);

	UPROPERTY(ReplicatedUsing = OnRep_ClassDefinition)
	TObjectPtr<const UFPSClassDefinition> ClassDefinition;

	UPROPERTY(ReplicatedUsing = OnRep_Upgrades)
	TArray<FFPSUpgradeEntry> Upgrades;

	UPROPERTY(Transient)
	FFPSAbilitySet_GrantedHandles ClassGrantedHandles;

	UPROPERTY(Transient)
	FFPSAbilitySet_GrantedHandles WeaponGrantedHandles;

	/** Server only: what each upgrade granted. Keys are kept alive by Upgrades. */
	TMap<const UFPSRunUpgradeDefinition*, FFPSAbilitySet_GrantedHandles> UpgradeGrantedHandles;

	UPROPERTY(Transient)
	FFPSAttackSpec ResolvedAttackSpec;
	
	/** Adds one modifier's payloads (× stacks) and delivery override (by priority) to a spec. */
	static void AddModifierToSpec(FFPSAttackSpec& Spec, const UFPSWeaponModifierDefinition& Modifier, int32 StackCount,
		bool& bDeliveryOverridden, int32& BestPriority);
	
	UFUNCTION()
	void OnRep_MagazineRounds();
	
	/** Server: Ammo went up (reload, refill) → drop fired rounds, insert new ones of IncomingRoundType at the bottom. */
	void OnAmmoChanged(const FOnAttributeChangeData& ChangeData);
	
	/** Index 0 = loaded last (fired last). Entries past the end count as basic. Owner + server only. */
	UPROPERTY(ReplicatedUsing = OnRep_MagazineRounds)
	TArray<TObjectPtr<const UFPSWeaponModifierDefinition>> MagazineRounds;
	
	/** Server only: the type new rounds get. */
	UPROPERTY()
	TObjectPtr<const UFPSWeaponModifierDefinition> IncomingRoundType;
	
	/** Delivery-priority state after weapon + upgrades, so a round's override competes fairly. */
	bool bResolvedDeliveryOverridden = false;
	
	int32 ResolvedDeliveryPriority = 0;
	
	/** Resolved spec per round type, rebuilt lazily; shared pointers keep addresses stable while the map grows. */
	mutable TMap<const UFPSWeaponModifierDefinition*, TSharedPtr<FFPSAttackSpec>> RoundSpecCache;
	
	FDelegateHandle AmmoChangedHandle;
	
};
