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
			"DeveloperSettings",
			"LevelSequence",
			"AudioMixer",
			"MovieScene",
			"SlateCore",
			"Slate",
			"MoviePlayer"
		});

		PublicIncludePaths.Add(ModuleDirectory);
	}
}
