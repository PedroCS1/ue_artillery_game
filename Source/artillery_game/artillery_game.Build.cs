// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

using UnrealBuildTool;

public class artillery_game : ModuleRules
{
	public artillery_game(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Merging files would make names clash: EosRooms.cpp opens the UE::Online namespace, and the tests reuse helper names.
		bUseUnity = false;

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
			"Niagara",
			"CascadeRuntime",
			"Slate",
			"SlateCore",
			"DeveloperSettings",
			"OnlineSubsystem",
			"OnlineSubsystemUtils"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { "RenderCore", "GeometryCore", "GeometryFramework", "GeometryScriptingCore" });

		// Rooms over the internet, in EosRooms.cpp.
		PrivateDependencyModuleNames.AddRange(new string[] { "CoreOnline", "EOSSDK", "EOSShared", "OnlineBase", "OnlineServicesInterface", "OnlineServicesCommon", "OnlineServicesEpicCommon" });

		PublicIncludePaths.AddRange(new string[] {
			"artillery_game",
			"artillery_game/Artillery",
			"artillery_game/Artillery/Menu",
			"artillery_game/Variant_Platforming",
			"artillery_game/Variant_Platforming/Animation",
			"artillery_game/Variant_Combat",
			"artillery_game/Variant_Combat/AI",
			"artillery_game/Variant_Combat/Animation",
			"artillery_game/Variant_Combat/Gameplay",
			"artillery_game/Variant_Combat/Interfaces",
			"artillery_game/Variant_Combat/UI",
			"artillery_game/Variant_SideScrolling",
			"artillery_game/Variant_SideScrolling/AI",
			"artillery_game/Variant_SideScrolling/Gameplay",
			"artillery_game/Variant_SideScrolling/Interfaces",
			"artillery_game/Variant_SideScrolling/UI"
		});

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
