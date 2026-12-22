using UnrealBuildTool;

public class ParagonWorld : ModuleRules
{
	public ParagonWorld(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",
			"AIModule",
			"NavigationSystem",
			"Niagara",
			"DeveloperSettings",
			"LevelSequence",
			"AudioMixer",
			"Niagara",
			"MovieScene",
			"SlateCore",
			"ChaosClothAssetEngine",
			"RenderCore",
			"RHI"
		});

		PublicIncludePaths.Add(ModuleDirectory);
	}
}
