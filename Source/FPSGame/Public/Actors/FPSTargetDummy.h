#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"           // AActor: base class
#include "AbilitySystemInterface.h"        // IAbilitySystemInterface: base interface
#include "GenericTeamAgentInterface.h"     // IGenericTeamAgentInterface: base interface; FGenericTeamId: by-value UPROPERTY
#include "Engine/TimerHandle.h"            // FTimerHandle: by-value member
#include "Engine/EngineTypes.h"            // EEndPlayReason
#include "FPSTargetDummy.generated.h"

class UAbilitySystemComponent;
class UFPSAbilitySystemComponent;
class UFPSHealthSet;
class UStaticMeshComponent;
struct FGameplayEffectSpec;
struct FOnAttributeChangeData;

/** Static enemy-team target with a health set. Shows damage numbers and resets after "dying". For testing attacks. */
UCLASS()
class FPSGAME_API AFPSTargetDummy : public AActor, public IAbilitySystemInterface, public IGenericTeamAgentInterface
{
	GENERATED_BODY()

public:
	AFPSTargetDummy();

	//~ IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	//~ IGenericTeamAgentInterface
	virtual FGenericTeamId GetGenericTeamId() const override { return TeamId; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void ResetHealth();
	void HandleOutOfHealth(AActor* DamageInstigator, AActor* DamageCauser, const FGameplayEffectSpec* DamageEffectSpec, float DamageMagnitude);
	void OnHealthChanged(const FOnAttributeChangeData& ChangeData);

	UPROPERTY(VisibleAnywhere, Category = "Dummy")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Dummy")
	TObjectPtr<UFPSAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UFPSHealthSet> HealthSet;

	UPROPERTY(EditAnywhere, Category = "Dummy", meta = (ClampMin = "1"))
	float StartingHealth = 500.f;

	UPROPERTY(EditAnywhere, Category = "Dummy", meta = (ClampMin = "0"))
	float StartingArmor = 0.f;

	UPROPERTY(EditAnywhere, Category = "Dummy", meta = (ClampMin = "0", Units = "s"))
	float ResetDelay = 2.f;

	UPROPERTY(EditAnywhere, Category = "Dummy")
	FGenericTeamId TeamId;

	FDelegateHandle OutOfHealthHandle;
	FDelegateHandle HealthChangedHandle;
	FTimerHandle ResetTimerHandle;
};
