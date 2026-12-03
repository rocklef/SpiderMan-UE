using UnrealBuildTool;

public class SpiderbenchEditorTarget : TargetRules
{
	public SpiderbenchEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("Spiderbench");
	}
}
