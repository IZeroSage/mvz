// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class MVZ : ModuleRules
{
	public MVZ(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"AudioMixer",
			"InputCore",
			"ApplicationCore",
			"EnhancedInput",
			"NavigationSystem",
			"ProceduralMeshComponent",
			"AnimGraphRuntime",
			"AnimationCore",
			"SlateCore",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate"
		});

		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new[] { "UnrealEd", "BlueprintGraph", "AnimGraph", "KismetCompiler", "Kismet", "BehaviorTreeEditor", "AIGraph" });
		}

		PublicIncludePaths.AddRange(new string[] {
			"MVZ",
			"MVZ/Variant_Horror",
			"MVZ/Variant_Horror/UI",
			"MVZ/Variant_Shooter",
			"MVZ/Variant_Shooter/AI",
			"MVZ/Variant_Shooter/UI",
			"MVZ/Variant_Shooter/Weapons"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
