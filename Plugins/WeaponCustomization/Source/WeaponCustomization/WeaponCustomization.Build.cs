// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class WeaponCustomization : ModuleRules
{
	public WeaponCustomization(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
		
		PublicIncludePaths.AddRange(
			new string[] {
				
			}
			);
				
		
		PrivateIncludePaths.AddRange(
			new string[] {
				// ... add other private include paths required here ...
			}
			);
			
		
		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"CoreUObject",
				"Core",
				"Engine",
				"GameplayTags",
			}
		);
		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"RenderCore",
				"Slate",
				"RHI",
				"SlateCore"
			}
		);
		
		
		DynamicallyLoadedModuleNames.AddRange(
			new string[]
			{
				// ... add any modules that your module loads dynamically here ...
			}
			);
	}
}
