using UnrealBuildTool;

public class ForARideTarget : TargetRules
{
	public ForARideTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game; DefaultBuildSettings = BuildSettingsVersion.Latest; IncludeOrderVersion = EngineIncludeOrderVersion.Latest; ExtraModuleNames.Add("ForARide");
	}
}
