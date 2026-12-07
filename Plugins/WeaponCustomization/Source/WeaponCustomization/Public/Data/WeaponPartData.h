#pragma once
#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Engine/DataAsset.h"
#include "WeaponPartData.generated.h"


UCLASS(Abstract)
class UWeaponPartData : public UPrimaryDataAsset
{
	GENERATED_BODY()
public:
	/** Which slot this part occupies. Declared by the subclass, not authored. */
	virtual FGameplayTag GetPartType() const PURE_VIRTUAL(UWeaponPartData::GetPartType, return FGameplayTag(););
	UPROPERTY(EditDefaultsOnly)
	TObjectPtr<USkeletalMesh> PartMesh;
};
UCLASS()
class UBarrelPartData : public UWeaponPartData
{
	GENERATED_BODY()
public:
	virtual FGameplayTag GetPartType() const override
	{
		return FGameplayTag::RequestGameplayTag(TEXT("Weapon.Part.Barrel"));
	}
};

UCLASS()
class UBarrelRibPartData : public UWeaponPartData
{
	GENERATED_BODY()
public: virtual FGameplayTag GetPartType() const override
	{
		return FGameplayTag::RequestGameplayTag(TEXT("Weapon.Part.BarrelRib"));
	}
};

UCLASS()
class UMagazineTubePartData : public UWeaponPartData
{
	GENERATED_BODY()
	public: virtual FGameplayTag GetPartType() const override
	{
		return FGameplayTag::RequestGameplayTag(TEXT("Weapon.Part.MagazineTube"));
	}
};

UCLASS()
class UGripPartData : public UWeaponPartData
{
	GENERATED_BODY()
public:
	virtual FGameplayTag GetPartType() const override
	{
		return FGameplayTag::RequestGameplayTag(TEXT("Weapon.Part.Grip"));
	}
};

UCLASS()
class UBufferTubePartData : public UWeaponPartData
{
	GENERATED_BODY()
public:
	virtual FGameplayTag GetPartType() const override
	{
		return FGameplayTag::RequestGameplayTag(TEXT("Weapon.Part.BufferTube"));
	}
};

UCLASS()
class UChargingHandlePartData : public UWeaponPartData
{
	GENERATED_BODY()
public:
	virtual FGameplayTag GetPartType() const override
	{
		return FGameplayTag::RequestGameplayTag(TEXT("Weapon.Part.ChargingHandle"));
	}
};

UCLASS()
class UHandguardPartData : public UWeaponPartData
{
	GENERATED_BODY()
public:
	virtual FGameplayTag GetPartType() const override
	{
		return FGameplayTag::RequestGameplayTag(TEXT("Weapon.Part.Handguard"));
	}
};

UCLASS()
class UStockPartData : public UWeaponPartData
{
	GENERATED_BODY()
public:
	virtual FGameplayTag GetPartType() const override
	{
		return FGameplayTag::RequestGameplayTag(TEXT("Weapon.Part.Stock"));
	}
};

UCLASS()
class UOpticCoverPartData : public UWeaponPartData
{
	GENERATED_BODY()
public: 
	virtual FGameplayTag GetPartType() const override
	{
		return FGameplayTag::RequestGameplayTag(TEXT("Weapon.Part.OpticCover"));
	}
};

