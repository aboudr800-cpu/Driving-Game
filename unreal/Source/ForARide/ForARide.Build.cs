using UnrealBuildTool;

public class ForARide : ModuleRules
{
	public ForARide(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "AudioMixer", "Slate", "SlateCore", "ApplicationCore", "WebBrowser", "UMG", "Json", "MeshDescription", "StaticMeshDescription", "RenderCore", "RHI" });
		if (Target.bBuildEditor) PrivateDependencyModuleNames.AddRange(new[] { "UnrealEd", "AssetRegistry" }); // for ARideWorld's Bake button
		PrivateDependencyModuleNames.AddRange(new[] { "Sockets", "Networking" }); // friends on one network, Game/RideLine.cpp
		// Friends anywhere, by way of Steam. Set bSteam to false if Unreal's Steamworks should be missing: everything else goes on working.
		bool bSteam = Target.Platform == UnrealTargetPlatform.Win64; PublicDefinitions.Add("RIDE_STEAM=" + (bSteam ? "1" : "0")); if (bSteam) { AddEngineThirdPartyPrivateStaticDependencies(Target, "Steamworks"); PrivateDependencyModuleNames.Add("SteamShared"); }
		PrivateDependencyModuleNames.Add("HairStrandsCore"); // hair and beards of people, Game/RidePerson.cpp
		PublicIncludePaths.Add(ModuleDirectory);
		if (Target.Platform == UnrealTargetPlatform.Win64) PublicSystemLibraries.AddRange(new[] { "dinput8.lib", "dxguid.lib", "dxgi.lib" }); // the steering wheel, Force/WheelLoop.cpp; the graphics card's memory, Force/CardMemory.cpp
		// The driving model is plain C++ shared with the checks in unreal/Tests, so its files are compiled one by one and never merged.
		bUseUnity = false;
		FPSemantics = FPSemanticsMode.Precise; // the same sums as in the browser game, not faster ones
	}
}
