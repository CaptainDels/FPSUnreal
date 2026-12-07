#include "PropertyFilter/WeaponPartSlotCustomization.h"

#include "AssetRegistry/AssetData.h"
#include "Data/WeaponPartData.h"
#include "Data/WeaponPartSlot.h"
#include "DetailWidgetRow.h"
#include "GameplayTagContainer.h"
#include "PropertyCustomizationHelpers.h"
#include "PropertyHandle.h"

void FWeaponPartSlotCustomization::CustomizeHeader(TSharedRef<IPropertyHandle> StructPropertyHandle, FDetailWidgetRow& HeaderRow, IPropertyTypeCustomizationUtils& CustomizationUtils)
{
	UE_LOG(LogTemp, Warning, TEXT("FWeaponPartSlotCustomization::CustomizeHeader"));

	TSharedPtr<IPropertyHandle> PartDataHandle = StructPropertyHandle->GetChildHandle(
		GET_MEMBER_NAME_CHECKED(FWeaponPartSlot, PartData));

	TSharedPtr<IPropertyHandle> KeyHandle = StructPropertyHandle->GetKeyHandle();

	auto GetSlotTag = [KeyHandle]() -> FGameplayTag
	{
		if (KeyHandle.IsValid())
		{
			void* RawKey = nullptr;
			if (KeyHandle->GetValueData(RawKey) == FPropertyAccess::Success && RawKey)
			{
				return *static_cast<FGameplayTag*>(RawKey);
			}
		}
		return FGameplayTag();
	};

	HeaderRow
	.NameContent()
	[
		StructPropertyHandle->CreatePropertyNameWidget()
	]
	.ValueContent()
	.MinDesiredWidth(250.f)
	[
		SNew(SObjectPropertyEntryBox)
		.PropertyHandle(PartDataHandle)
		.AllowedClass(UWeaponPartData::StaticClass())
		.ThumbnailPool(CustomizationUtils.GetThumbnailPool())
		.OnShouldFilterAsset_Lambda([GetSlotTag](const FAssetData& AssetData)
		{
			// true == filter OUT
			const UClass* AssetClass = AssetData.GetClass();
			if (!AssetClass || !AssetClass->IsChildOf(UWeaponPartData::StaticClass()))
			{
				return true;
			}

			const UWeaponPartData* CDO = Cast<UWeaponPartData>(AssetClass->GetDefaultObject());
			return !CDO || CDO->GetPartType() != GetSlotTag();
		})
	];
}
