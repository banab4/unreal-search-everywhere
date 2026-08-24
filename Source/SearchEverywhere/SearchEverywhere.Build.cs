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
	}
}
