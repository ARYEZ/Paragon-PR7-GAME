using UnrealBuildTool;

public class ParagonWorld : ModuleRules
{
	public ParagonWorld(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"ImageCore",
			"CoreUObject",
			"Engine",
			"Niagara",
			"InputCore",
			"EnhancedInput",
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",
			"AIModule",
			"NavigationSystem",
			"Niagara",
			"DeveloperSettings",
			"Json",
			"LevelSequence",
			"AudioMixer",
			"MovieScene",
			"SlateCore",
			"ChaosClothAssetEngine",
			"RenderCore",
			"RHI"
		});

		PublicIncludePaths.Add(ModuleDirectory);
	}
}
