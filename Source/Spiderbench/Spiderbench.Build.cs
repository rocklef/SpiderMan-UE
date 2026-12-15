using UnrealBuildTool;

public class Spiderbench : ModuleRules
{
	public Spiderbench(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "AssetRegistry", "AnimGraphRuntime", "AnimationCore", "PhysicsControl", "PhysicsCore", "Json", "CinematicCamera", "RenderCore", "RHI" });
	}
}
