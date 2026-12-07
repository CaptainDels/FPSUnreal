using UnrealBuildTool;
public class WeaponCustomizationEditor : ModuleRules
{
	public WeaponCustomizationEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"CoreUObject",
				"Engine",
				"GameplayTags",
				"WeaponCustomization"
			}
		);
		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"Slate",
				"SlateCore",
				"UnrealEd",
				"PropertyEditor",
				"Blutility",
				"SkeletalMeshEditor",
				"MeshDescription",
				"StaticMeshDescription",
				"MeshReductionInterface",
				"AssetRegistry",
				"SkeletalMeshDescription",
				"SkeletalMeshModifiers",
				"EditorScriptingUtilities"
			}
		);
	}
}