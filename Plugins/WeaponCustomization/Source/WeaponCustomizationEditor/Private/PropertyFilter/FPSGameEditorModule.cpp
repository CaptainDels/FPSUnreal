#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "PropertyFilter/WeaponPartSlotCustomization.h"
#include "PropertyFilter/WeaponAttachmentSlotCustomization.h"

class FWeaponCustomizationEditorModule : public IModuleInterface
{
public:

	virtual void StartupModule() override
	{
		UE_LOG(LogTemp, Warning, TEXT("FPSGameEditor module started"));

		FPropertyEditorModule& PropertyModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");

		PropertyModule.RegisterCustomPropertyTypeLayout(
			"WeaponPartSlot",
			FOnGetPropertyTypeCustomizationInstance::CreateStatic(&FWeaponPartSlotCustomization::MakeInstance));
		
		PropertyModule.RegisterCustomPropertyTypeLayout(
			"WeaponAttachmentSlot",
			FOnGetPropertyTypeCustomizationInstance::CreateStatic(&FWeaponAttachmentSlotCustomization::MakeInstance));

		PropertyModule.NotifyCustomizationModuleChanged();
	}

	virtual void ShutdownModule() override
	{
		if (!UObjectInitialized())
		{
			return;
		}

		if (FModuleManager::Get().IsModuleLoaded("PropertyEditor"))
		{
			FPropertyEditorModule& PropertyModule = FModuleManager::GetModuleChecked<FPropertyEditorModule>("PropertyEditor");
			PropertyModule.UnregisterCustomPropertyTypeLayout("WeaponPartSlot");
			PropertyModule.UnregisterCustomPropertyTypeLayout("WeaponAttachmentSlot");
		}
	}
};

IMPLEMENT_MODULE(FWeaponCustomizationEditorModule, WeaponCustomizationEditor)
