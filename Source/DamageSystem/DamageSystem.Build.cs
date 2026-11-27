// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class DamageSystem : ModuleRules
{
	public DamageSystem(ReadOnlyTargetRules Target) : base(Target)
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
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",
			"PhysicsCore",
			"NetCore"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });

		PublicIncludePaths.AddRange(new string[] {
			"DamageSystem",
			"DamageSystem/GAS",
			"DamageSystem/Variant_Platforming",
			"DamageSystem/Variant_Platforming/Animation",
			"DamageSystem/Variant_Combat",
			"DamageSystem/Variant_Combat/AI",
			"DamageSystem/Variant_Combat/Animation",
			"DamageSystem/Variant_Combat/Gameplay",
			"DamageSystem/Variant_Combat/Interfaces",
			"DamageSystem/Variant_Combat/UI",
			"DamageSystem/Variant_SideScrolling",
			"DamageSystem/Variant_SideScrolling/AI",
			"DamageSystem/Variant_SideScrolling/Gameplay",
			"DamageSystem/Variant_SideScrolling/Interfaces",
			"DamageSystem/Variant_SideScrolling/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
