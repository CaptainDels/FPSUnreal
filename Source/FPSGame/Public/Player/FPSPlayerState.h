
#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/PlayerState.h"
#include "FPSPlayerState.generated.h"

class UFPSLoadoutComponent;
class UAbilitySystemComponent;
class UFPSAbilitySystemComponent;
class UFPSHealthSet;
class UFPSMovementSet;
class UFPSEnergySet;
class UFPSWeaponSet;
class UFPSClassDefinition;
class UFPSAugmentChoiceComponent;
class UFPSEconomySet;
class UFPSShopComponent;
class FLifetimeProperty;

UCLASS()
class FPSGAME_API AFPSPlayerState : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()
public:
	AFPSPlayerState();
	//IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	
	UFPSAbilitySystemComponent* GetFPSAbilitySystemComponent() const {return FPSAbilitySystemComponent;}
	UFPSLoadoutComponent* GetLoadoutComponent() const {return LoadoutComponent;}
	UFPSAugmentChoiceComponent* GetAugmentChoiceComponent() const { return AugmentChoiceComponent; }

	
	const UFPSHealthSet* GetHealthSet() const { return HealthSet; }
	const UFPSMovementSet* GetMovementSet() const { return MovementSet; }
	const UFPSWeaponSet* GetWeaponSet() const { return WeaponSet; }
	const UFPSEnergySet* GetEnergySet() const { return EnergySet; }
	
	const UFPSEconomySet* GetEconomySet() const { return EconomySet; }
	UFPSShopComponent* GetShopComponent() const { return ShopComponent; }

	/** Class picked in the lobby (replicated so the lobby shows it; carried to the game level by CopyProperties). */
	const UFPSClassDefinition* GetSelectedClass() const { return SelectedClass; }
	/** Server only. */
	void SetSelectedClass(const UFPSClassDefinition* InClass);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	/** Seamless travel / reconnect: copies our data into the PlayerState of the new level. */
	virtual void CopyProperties(APlayerState* NewPlayerState) override;

	
protected:
	UPROPERTY(VisibleAnywhere, Category="Abilities")
	TObjectPtr<UFPSAbilitySystemComponent> FPSAbilitySystemComponent;
	UPROPERTY(VisibleAnywhere, Category = "Loadout")
	TObjectPtr<UFPSLoadoutComponent> LoadoutComponent;
	UPROPERTY(VisibleAnywhere, Category = "Loadout")
	TObjectPtr<UFPSAugmentChoiceComponent> AugmentChoiceComponent;
	UPROPERTY()
	TObjectPtr<UFPSHealthSet> HealthSet;
	UPROPERTY()
	TObjectPtr<UFPSMovementSet> MovementSet;
	UPROPERTY()
	TObjectPtr<UFPSWeaponSet> WeaponSet;
	UPROPERTY()
	TObjectPtr<UFPSEnergySet> EnergySet;
	UPROPERTY()
	TObjectPtr<UFPSEconomySet> EconomySet;
	UPROPERTY(VisibleAnywhere, Category = "Loadout")
	TObjectPtr<UFPSShopComponent> ShopComponent;
	UPROPERTY(Replicated, VisibleInstanceOnly, Category = "Loadout")
	TObjectPtr<const UFPSClassDefinition> SelectedClass;
};
