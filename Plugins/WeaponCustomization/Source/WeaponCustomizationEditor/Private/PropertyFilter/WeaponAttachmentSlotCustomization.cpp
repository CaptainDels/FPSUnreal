#include "PropertyFilter/WeaponAttachmentSlotCustomization.h"
#include "Data/WeaponAttachmentData.h"
#include "Data/WeaponPartSlot.h"
#include "DetailWidgetRow.h"
#include "PropertyCustomizationHelpers.h"
#include "PropertyHandle.h"
void FWeaponAttachmentSlotCustomization::CustomizeHeader(TSharedRef<IPropertyHandle> StructPropertyHandle, FDetailWidgetRow& HeaderRow, IPropertyTypeCustomizationUtils& CustomizationUtils)
{
	TSharedPtr<IPropertyHandle> AttachmentDataHandle = StructPropertyHandle->GetChildHandle(
		GET_MEMBER_NAME_CHECKED(FWeaponAttachmentSlot, AttachmentData));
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
		.PropertyHandle(AttachmentDataHandle)
		.AllowedClass(UWeaponAttachmentData::StaticClass())
		.ThumbnailPool(CustomizationUtils.GetThumbnailPool())
		.OnShouldFilterAsset_Lambda([GetSlotTag](const FAssetData& AssetData)
		{
			// true == filter OUT
			const UClass* AssetClass = AssetData.GetClass();
			if (!AssetClass || !AssetClass->IsChildOf(UWeaponAttachmentData::StaticClass())
				|| AssetClass->HasAnyClassFlags(CLASS_Abstract))
			{
				return true;
			}
			const UWeaponAttachmentData* CDO = Cast<UWeaponAttachmentData>(AssetClass->GetDefaultObject());
			return !CDO || CDO->GetPartType() != GetSlotTag();
		})
	];
}