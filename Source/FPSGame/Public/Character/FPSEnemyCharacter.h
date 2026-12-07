#pragma once

#include "CoreMinimal.h"
#include "Character/FPSCharacterBase.h"   // AFPSCharacterBase: base class
#include "Engine/EngineTypes.h"           // EEndPlayReason
#include "FPSEnemyCharacter.generated.h"

class FObjectInitializer;
class UFPSAbilitySystemComponent;
class UFPSEnemyDefinition;
class UFPSHealthSet;
class UFPSMovementSet;
class FLifetimeProperty;
struct FFPSAttackSpec;
struct FGameplayTag;
struct FOnAttributeChangeData;

/** AI-controlled fighter. Owns its ASC (Minimal replication); everything it is comes from an UFPSEnemyDefinition. */
UCLASS()
class FPSGAME_API AFPSEnemyCharacter : public AFPSCharacterBase
{
	GENERATED_BODY()

public:
	AFPSEnemyCharacter(const FObjectInitializer& ObjectInitializer);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	//~ AFPSCharacterBase
	virtual UFPSAbilitySystemComponent* GetFPSAbilitySystemComponent() const override;

	//~ IFPSCombatInterface
	virtual const FFPSAttackSpec* GetAttackSpec(const FGameplayTag& AttackSlot, int32 RoundIndex = INDEX_NONE) const override;


	/** Server, between SpawnActorDeferred and FinishSpawning (spawn director). */
	void SetEnemyDefinition(const UFPSEnemyDefinition* InDefinition);
	const UFPSEnemyDefinition* GetEnemyDefinition() const { return EnemyDefinition; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void GrantDefinition();
	void OnHealthChanged(const FOnAttributeChangeData& ChangeData);
	
	/** Local machines (non-shipping): a world-space ImGui health bar, shown while alive and below max health. */
	void RegisterHealthBar();
	bool ShouldShowHealthBar() const;
	void DrawHealthBar() const;
	/** Past this distance from the camera, no health bar. */
	UPROPERTY(EditAnywhere, Category = "FPS|Debug", meta = (ClampMin = "0", Units = "cm"))
	float HealthBarMaxDistance = 5000.f;
	/** Height of the bar above the top of the capsule. */
	UPROPERTY(EditAnywhere, Category = "FPS|Debug", meta = (Units = "cm"))
	float HealthBarHeightOffset = 30.f;

	UPROPERTY(VisibleAnywhere, Category = "FPS|Abilities")
	TObjectPtr<UFPSAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UFPSHealthSet> HealthSet;

	UPROPERTY()
	TObjectPtr<UFPSMovementSet> MovementSet;

	/** What this enemy is. Set on the Blueprint (placed enemies) or by the spawner. Sent once to clients. */
	UPROPERTY(EditAnywhere, Replicated, Category = "FPS|Enemy")
	TObjectPtr<const UFPSEnemyDefinition> EnemyDefinition;

	/** Floating damage numbers above the head (non-shipping builds). */
	UPROPERTY(EditAnywhere, Category = "FPS|Debug")
	bool bShowDamageNumbers = true;

	FDelegateHandle HealthChangedHandle;
};
