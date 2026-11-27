// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class TheWalkingDead : ModuleRules
{
	public TheWalkingDead(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate",
			"Niagara"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });

		PublicIncludePaths.AddRange(new string[] {
			"TheWalkingDead",
			"TheWalkingDead/Variant_Horror",
			"TheWalkingDead/Variant_Horror/UI",
			"TheWalkingDead/Variant_Shooter",
			"TheWalkingDead/Variant_Shooter/AI",
			"TheWalkingDead/Variant_Shooter/UI",
			"TheWalkingDead/Variant_Shooter/Weapons"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
