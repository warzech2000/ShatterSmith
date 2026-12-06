using UnrealBuildTool;

public class ShatterSmithEffects : ModuleRules
{
	public ShatterSmithEffects(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"DeveloperSettings",
			"GameplayTags",
			"GameplayAbilities",
			"GameplayTasks",
			"ShatterSmith"
		});
	}
}
