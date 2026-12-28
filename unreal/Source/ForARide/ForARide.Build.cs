using UnrealBuildTool;

public class ForARide : ModuleRules
{
	public ForARide(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore" });
		PublicIncludePaths.Add(ModuleDirectory);
		// The driving model is plain C++ shared with the checks in unreal/Tests, so its files are compiled one by one and never merged.
		bUseUnity = false;
		FPSemantics = FPSemanticsMode.Precise; // the same sums as in the browser game, not faster ones
	}
}
