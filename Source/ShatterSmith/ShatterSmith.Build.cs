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
			"FieldSystemEngine",
			"MeshDescription",
			"StaticMeshDescription"
		});

		// frozen debris needs the ISM pool module, it only has these names from 5.6
		if (Target.Version.MajorVersion > 5 || Target.Version.MinorVersion >= 6)
		{
			PrivateDependencyModuleNames.Add("ISMPool");
		}
	}
}
