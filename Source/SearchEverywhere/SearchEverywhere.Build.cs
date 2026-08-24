using UnrealBuildTool;

public class SearchEverywhere : ModuleRules
{
	public SearchEverywhere(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core"
			}
		);

		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"AppFramework",
				"AssetRegistry",
				"ContentBrowser",
				"CoreUObject",
				"Engine",
				"InputCore",
				"LevelEditor",
				"Settings",
				"Slate",
				"SlateCore",
				"ToolMenus",
				"UnrealEd"
			}
		);
	}
}
