#pragma once
#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Engine/DataAsset.h"
#include "WeaponAttachmentData.generated.h"


UCLASS(Abstract)
class UWeaponAttachmentData : public UPrimaryDataAsset
{
	GENERATED_BODY()
public:
	/** Which slot this attachment occupies. Declared by the subclass, not authored. */
	virtual FGameplayTag GetPartType() const PURE_VIRTUAL(UWeaponPartData::GetPartType, return FGameplayTag(););
	UPROPERTY(EditDefaultsOnly)
	TObjectPtr<USkeletalMesh> PartMesh;
};

UCLASS()
class UOpticAttachmentData : public UWeaponAttachmentData
{
	GENERATED_BODY()
public:
	virtual FGameplayTag GetPartType() const override
	{
		return FGameplayTag::RequestGameplayTag(TEXT("Weapon.Attachment.Optic"));
	}
};
UCLASS()
class UScopeAttachmentData : public UWeaponAttachmentData
{
	GENERATED_BODY()
public:
	virtual FGameplayTag GetPartType() const override
	{
		return FGameplayTag::RequestGameplayTag(TEXT("Weapon.Attachment.Scope"));
	}
};
UCLASS()
class UMagazineAttachmentData : public UWeaponAttachmentData
{
	GENERATED_BODY()
public:
	virtual FGameplayTag GetPartType() const override
	{
		return FGameplayTag::RequestGameplayTag(TEXT("Weapon.Attachment.Magazine"));
	}
};
UCLASS()
class UForegripAttachmentData : public UWeaponAttachmentData
{
	GENERATED_BODY()
public:
	virtual FGameplayTag GetPartType() const override
	{
		return FGameplayTag::RequestGameplayTag(TEXT("Weapon.Attachment.Foregrip"));
	}
};
UCLASS()
class UFlashlightAttachmentData : public UWeaponAttachmentData
{
	GENERATED_BODY()
public:
	virtual FGameplayTag GetPartType() const override
	{
		return FGameplayTag::RequestGameplayTag(TEXT("Weapon.Attachment.Flashlight"));
	}
};
UCLASS()
class ULaserAttachmentData : public UWeaponAttachmentData
{
	GENERATED_BODY()
public:
	virtual FGameplayTag GetPartType() const override
	{
		return FGameplayTag::RequestGameplayTag(TEXT("Weapon.Attachment.Laser"));
	}
};
UCLASS(Abstract)
class UMuzzleDeviceAttachmentData : public UWeaponAttachmentData
{
	GENERATED_BODY()
public:
	virtual FGameplayTag GetPartType() const override
	{
		return FGameplayTag::RequestGameplayTag(TEXT("Weapon.Attachment.MuzzleDevice"));
	}
};

UCLASS()
class USuppressorAttachmentData : public UMuzzleDeviceAttachmentData
{
	GENERATED_BODY()
};

UCLASS()
class UMuzzleAttachmentData : public UMuzzleDeviceAttachmentData
{
	GENERATED_BODY()
};
