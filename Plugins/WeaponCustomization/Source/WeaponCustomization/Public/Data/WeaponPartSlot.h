#pragma once
#include "CoreMinimal.h"
#include "WeaponPartSlot.generated.h"
class UWeaponAttachmentData;
class UWeaponPartData;
USTRUCT()
struct FWeaponPartSlot
{
	GENERATED_BODY()
	UPROPERTY(EditDefaultsOnly)
	TObjectPtr<UWeaponPartData> PartData;
};

USTRUCT()
struct FWeaponAttachmentSlot
{
	GENERATED_BODY()
	UPROPERTY(EditDefaultsOnly)
	TObjectPtr<UWeaponAttachmentData> AttachmentData;
};