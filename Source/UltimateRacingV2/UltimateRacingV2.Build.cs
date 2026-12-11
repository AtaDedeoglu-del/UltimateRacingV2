// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class UltimateRacingV2 : ModuleRules
{
	public UltimateRacingV2(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"ChaosVehicles",
			"PhysicsCore",
			"UMG",
			"Slate",
			"SlateCore",
			"DeveloperSettings",
			"ProceduralMeshComponent",
			"AIModule",
			"GameplayTasks",
			"RenderCore",
			"RHI",
			"MoviePlayer",
			"AudioMixer"
		});

		PublicIncludePaths.AddRange(new string[] {
			"UltimateRacingV2",
			"UltimateRacingV2/SportsCar",
			"UltimateRacingV2/OffroadCar",
			"UltimateRacingV2/Variant_OffRoad",
			"UltimateRacingV2/Variant_TimeTrial",
			"UltimateRacingV2/Variant_TimeTrial/UI"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { "ApplicationCore" });

		// Ultimate Racing V2 game systems live under Core/, Vehicles/, Camera/, Race/, AI/, UI/ and Tests/
		// and are included relative to the module root (e.g. #include "Race/URRaceTrack.h").

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
