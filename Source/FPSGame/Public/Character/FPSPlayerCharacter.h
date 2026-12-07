#pragma once

#include "CoreMinimal.h"
#include "Character/FPSCharacterBase.h"
#include "FPSPlayerCharacter.generated.h"

class AController;
class FObjectInitializer;
class UCameraComponent;
class UFPSAbilitySystemComponent;
class UFPSCharacterAnimationTable;
class UFPSClassDefinition;
class UFPSLoadoutComponent;
class UFPSWeaponDefinition;
class UMaterialInstanceDynamic;
class USkeletalMeshComponent;
class USpringArmComponent;
class UStaticMeshComponent;
struct FFPSAttackSpec;
struct FFPSPerRoundReloadTiming;
struct FGameplayTag;

UCLASS()
class FPSGAME_API AFPSPlayerCharacter : public AFPSCharacterBase
{
	GENERATED_BODY()

public:
	AFPSPlayerCharacter(const FObjectInitializer& ObjectInitializer);

	// =====================================================================
	//  Possession and ability system
	// =====================================================================

	virtual void PossessedBy(AController* NewController) override;
	virtual void UnPossessed() override;
	virtual void OnRep_PlayerState() override;

	//~ AFPSCharacterBase
	virtual UFPSAbilitySystemComponent* GetFPSAbilitySystemComponent() const override;

	// =====================================================================
	//  Combat (IFPSCombatInterface)
	// =====================================================================

	/** Locally controlled: the camera's exact view (center of the screen). Otherwise: eyes + control rotation. */
	virtual void GetAimRay(FVector& OutOrigin, FVector& OutDirection) const override;
	virtual const FFPSAttackSpec* GetAttackSpec(const FGameplayTag& AttackSlot, int32 RoundIndex = INDEX_NONE) const override;
	virtual void OnLocalWeaponFired() override;
	virtual float GetSpreadBloom() const override;
	virtual void AddSpreadBloom() override;
	virtual float GetMovementSpread() const override;
	virtual float GetReloadCommitFraction() const override;
	virtual bool GetPerRoundReloadTiming(FFPSPerRoundReloadTiming& OutTiming) const override;
	virtual void OnRechamberStarted(float Duration) override;

	/** Local shots fired by this machine's predicted Fire ability (never replicated: feel only). */
	int32 GetLocalShotCount() const { return LocalShotCount; }

	/** Duration of the current / last rechamber (s), as GA_Rebolt runs it. 0 = none yet. */
	float GetRechamberDuration() const { return RechamberDuration; }

	// =====================================================================
	//  Movement
	// =====================================================================

	/** WASD from the controller, in input space: X = right, Y = forward. */
	void Move(const FVector2D& MoveInput);

	// =====================================================================
	//  Components
	// =====================================================================

	UCameraComponent* GetFirstPersonCamera() const { return FirstPersonCamera; }
	USkeletalMeshComponent* GetFirstPersonArms() const { return FirstPersonArms; }
	USkeletalMeshComponent* GetFirstPersonLegs() const { return FirstPersonLegs; }
	USkeletalMeshComponent* GetFirstPersonWeapon() const { return FirstPersonWeapon; }
	USkeletalMeshComponent* GetThirdPersonWeapon() const { return ThirdPersonWeapon; }

	// =====================================================================
	//  Presentation
	// =====================================================================

	/** Fades the sight reticle on the first-person weapon (0 = hidden, 1 = shown). */
	void SetReticleVisibility(float Visibility);

	/** Shows / hides the first-person spare magazine (driven by the arms' Spare Magazine window). */
	void SetSpareMagazineVisible(bool bVisible);

	// =====================================================================
	//  Data access
	// =====================================================================

	/** The current class's animation table (via PlayerState → loadout → class). Null until the class is known. */
	const UFPSCharacterAnimationTable* GetCharacterAnimationTable() const;

	/** The current class's weapon (via PlayerState → loadout). Null until the class is known. */
	const UFPSWeaponDefinition* GetWeaponDefinition() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnDeathFinished() override;

private:
	// =====================================================================
	//  Ability system
	// =====================================================================

	void InitAbilitySystem();

	/** ASC lives on the PlayerState; cached weakly once actor info is set. */
	TWeakObjectPtr<UFPSAbilitySystemComponent> AbilitySystemComponent;

	// =====================================================================
	//  Components
	// =====================================================================

	/** Shared setup of the first-person meshes: owner-only, no collision, no shadow, animated only when rendered. */
	static void ConfigureFirstPersonMesh(USkeletalMeshComponent& FirstPersonMesh);

	/** Camera boom on the capsule; length 0, follows the control rotation (pitch + yaw). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS|View", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS|View", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCameraComponent> FirstPersonCamera;

	/** Arms seen by the controlling player only (OnlyOwnerSee). Mesh + AnimBP are set on the Blueprint. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS|View", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USkeletalMeshComponent> FirstPersonArms;

	/** Legs seen by the controlling player only (looking down). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS|View", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USkeletalMeshComponent> FirstPersonLegs;

	/** Weapon seen by the controlling player only, on the arms' "Weapon" socket. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS|View", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USkeletalMeshComponent> FirstPersonWeapon;

	/** Weapon seen by everyone else, on the third-person body's "Weapon" socket. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS|View", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USkeletalMeshComponent> ThirdPersonWeapon;

	/** Spare magazine on the first-person weapon's spare magazine bone during the reload (mesh + bone from the weapon's visual data). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS|View", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> FirstPersonSpareMagazine;

	// =====================================================================
	//  Weapon visuals
	// =====================================================================

	void BindWeaponVisuals();
	void UnbindWeaponVisuals();
	void OnClassDefinitionChanged(const UFPSClassDefinition* NewClassDefinition);
	void ApplyWeaponVisuals(const UFPSWeaponDefinition* Weapon);

	/** Finds the first-person weapon materials that have the reticle parameter and gives them dynamic instances. */
	void CacheReticleMaterials(const UFPSWeaponDefinition* Weapon);

	/** Loadout we listen to for class (= weapon) changes; it lives on the PlayerState and outlives this body. */
	TWeakObjectPtr<UFPSLoadoutComponent> WatchedLoadout;
	FDelegateHandle ClassChangedHandle;

	/** First-person weapon materials exposing the reticle parameter (only those slots get a dynamic instance). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> ReticleMaterials;
	FName ReticleParameter;

	/** Last value written (-1 = force the next write). */
	float CurrentReticleVisibility = -1.f;

	// =====================================================================
	//  Combat state
	// =====================================================================

	int32 LocalShotCount = 0;

	/** Spread bloom right after the last shot, and when that was (world time). The current value is derived from them. */
	float SpreadBloomAtLastShot = 0.f;
	double LastSpreadShotTime = -1.0e9;

	/** Set by GA_Rebolt when it starts: the arms stretch RechamberSequence over it. */
	float RechamberDuration = 0.f;
};
