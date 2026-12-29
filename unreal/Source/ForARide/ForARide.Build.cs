using UnrealBuildTool;

public class ForARide : ModuleRules
{
	public ForARide(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "AudioMixer", "Slate", "SlateCore", "Json", "MeshDescription", "StaticMeshDescription" });
		if (Target.bBuildEditor) PrivateDependencyModuleNames.AddRange(new[] { "UnrealEd", "AssetRegistry" }); // for ARideWorld's Bake button
		PublicIncludePaths.Add(ModuleDirectory);
		if (Target.Platform == UnrealTargetPlatform.Win64) PublicSystemLibraries.AddRange(new[] { "dinput8.lib", "dxguid.lib" }); // the steering wheel, Force/WheelLoop.cpp
		// The driving model is plain C++ shared with the checks in unreal/Tests, so its files are compiled one by one and never merged.
		bUseUnity = false;
		FPSemantics = FPSemanticsMode.Precise; // the same sums as in the browser game, not faster ones
	}
}
