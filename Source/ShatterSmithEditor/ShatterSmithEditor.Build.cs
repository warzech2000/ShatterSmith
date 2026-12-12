using UnrealBuildTool;

public class ShatterSmithEditor : ModuleRules
{
	public ShatterSmithEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"ShatterSmith",
			"ShatterSmithEffects"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"UnrealEd",
			"StaticMeshEditor",
			"Slate",
			"SlateCore",
			"ToolMenus",
			"ContentBrowser",
			"AssetTools",
			"AssetRegistry",
			"GameplayTags",
			"PhysicsCore",
			"Chaos",
			"GeometryCollectionEngine",
			"DataflowCore",
			"PlanarCut",
			"FractureEngine"
		});
	}
}
