#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Engine/DataAsset.h"
#include "WeaponBaseIdentity.generated.h"

UCLASS()
class UWeaponBaseIdentity : public UPrimaryDataAsset
{
	GENERATED_BODY()
	
public :
	UPROPERTY(EditDefaultsOnly)
	TObjectPtr<USkeletalMesh> BaseMesh;
#if WITH_EDITOR
	/** Adds a NecessaryParts entry for every Weapon.Part tag whose bone exists on the Base Mesh. */
	void SyncNecessaryPartsFromBaseMesh();
#endif
	
	/** The part slots this weapon requires. */
	const TArray<FGameplayTag>& GetNecessaryParts() const { return NecessaryParts; }
	
private:

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
	
	UPROPERTY(EditDefaultsOnly, meta = (Categories = "Weapon.Part"))
	TArray<FGameplayTag> NecessaryParts;
	
	UPROPERTY(EditDefaultsOnly, meta = (Categories = "Weapon.Attachment"))
	TArray<FGameplayTag> BannedAttachments;
	
	UPROPERTY(EditDefaultsOnly, meta = (Categories = "Weapon.FireMode"))
	TArray<FGameplayTag> PossibleFireModes;
	
	UPROPERTY(EditDefaultsOnly, meta = (Categories = "Weapon.Type"))
	FGameplayTag WeaponType;
	
	float BaseReloadSpeed;
	float BaseRechamberSpeed;
	float BaseHolsterTime;
	float BaseFireRate;
	
	
	
};
