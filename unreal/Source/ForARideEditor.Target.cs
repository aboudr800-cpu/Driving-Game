using UnrealBuildTool;

public class ForARideEditorTarget : TargetRules
{
	public ForARideEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor; DefaultBuildSettings = BuildSettingsVersion.Latest; IncludeOrderVersion = EngineIncludeOrderVersion.Latest; ExtraModuleNames.Add("ForARide");
	}
}
