// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class FPSGame : ModuleRules
{
	public FPSGame(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "GameplayTags", "GameplayAbilities", "GameplayTasks", "AIModule", "StateTreeModule", "GameplayStateTreeModule", "ImGui", "ImGuiLibrary", "ModelViewViewModel", "OnlineSubsystem" });
		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore", "UMG", "MeshDescription", "StaticMeshDescription", "SkeletalMeshDescription", "CableComponent", "NetCore", "NavigationSystem", "OnlineSubsystemUtils", "AnimGraphRuntime" });
	}
}
