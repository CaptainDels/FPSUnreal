#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"        // ACharacter: base class
#include "AbilitySystemInterface.h"         // IAbilitySystemInterface: base interface
#include "GenericTeamAgentInterface.h"      // IGenericTeamAgentInterface: base interface; FGenericTeamId: by-value UPROPERTY
#include "Interfaces/FPSCombatInterface.h"  // IFPSCombatInterface: base interface
#include "Engine/TimerHandle.h"             // FTimerHandle: by-value member
#include "Engine/EngineTypes.h"             // EEndPlayReason
#include "FPSCharacterBase.generated.h"

class AActor;
class FObjectInitializer;
class UAbilitySystemComponent;
class UFPSAbilitySystemComponent;
class UFPSCharacterMovementComponent;
class UFPSHealthSet;
struct FGameplayEffectSpec;
struct FHitResult;
class FLifetimeProperty;

/** Everything that fights: players and AI enemies. Shared code depends on this class, never on a subclass. */
UCLASS(Abstract)
class FPSGAME_API AFPSCharacterBase : public ACharacter,
	public IAbilitySystemInterface, public IFPSCombatInterface, public IGenericTeamAgentInterface
{
	GENERATED_BODY()

public:
	AFPSCharacterBase(const FObjectInitializer& ObjectInitializer);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Sends Event.Movement.Landed to this fighter's ASC so abilities (Jump, landing attacks…) can react. */
	virtual void Landed(const FHitResult& Hit) override;

	//~ IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	/** Where the ASC comes from is the subclass's business (PlayerState for players, self for enemies). */
	virtual UFPSAbilitySystemComponent* GetFPSAbilitySystemComponent() const
		PURE_VIRTUAL(AFPSCharacterBase::GetFPSAbilitySystemComponent, return nullptr;);

	//~ IFPSCombatInterface
	virtual void GetAimRay(FVector& OutOrigin, FVector& OutDirection) const override;

	//~ IGenericTeamAgentInterface
	virtual void SetGenericTeamId(const FGenericTeamId& NewTeamID) override;
	virtual FGenericTeamId GetGenericTeamId() const override;

	UFPSCharacterMovementComponent* GetFPSCharacterMovementComponent() const;

	bool IsDead() const { return bIsDead; }

protected:
	/** Subclasses call this once the ASC's actor info points at this pawn. */
	virtual void OnAbilitySystemInitialized();

	/** Server: start listening to the ASC's health set. Called from OnAbilitySystemInitialized. */
	void BindHealthSet();

	/** Stop listening. Players MUST call this before their persistent ASC moves to another pawn. */
	void UnbindHealthSet();

	/** All machines, once: the body stops moving and colliding. Override for subclass visuals; call Super. */
	virtual void OnDeathStarted();

	/** Server, DeathDuration after death. Default: destroy the body (enemies). Players override to respawn. */
	virtual void OnDeathFinished();

	/** Blueprint hook for death visuals/sound (all machines). */
	UFUNCTION(BlueprintImplementableEvent, Category = "FPS|Death", meta = (DisplayName = "On Death Started"))
	void K2_OnDeathStarted();

	UPROPERTY(EditDefaultsOnly, Category = "Team")
	FGenericTeamId TeamId;

	/** Seconds between death and OnDeathFinished (respawn / despawn). */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Death", meta = (ClampMin = "0", Units = "s"))
	float DeathDuration = 3.f;

private:
	void HandleOutOfHealth(AActor* DamageInstigator, AActor* DamageCauser, const FGameplayEffectSpec* DamageEffectSpec, float DamageMagnitude);
	void SendDeathEvents(UAbilitySystemComponent& ASC, AActor* DamageInstigator);

	UFUNCTION()
	void OnRep_IsDead();

	UPROPERTY(ReplicatedUsing = OnRep_IsDead)
	bool bIsDead = false;

	TWeakObjectPtr<const UFPSHealthSet> BoundHealthSet;
	FDelegateHandle OutOfHealthHandle;
	FTimerHandle DeathTimerHandle;
};
