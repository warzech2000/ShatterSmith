using UnrealBuildTool;

public class ShatterSmith : ModuleRules
{
	public ShatterSmith(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"DeveloperSettings",
			"GameplayTags",
			"PhysicsCore"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Chaos",
			"GeometryCollectionEngine",
			"FieldSystemEngine"
		});
	}
}
