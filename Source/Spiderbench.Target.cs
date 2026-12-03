using UnrealBuildTool;

public class SpiderbenchTarget : TargetRules
{
	public SpiderbenchTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("Spiderbench");
	}
}
