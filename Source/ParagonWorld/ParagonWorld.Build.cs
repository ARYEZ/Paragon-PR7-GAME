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
			"PhysicsCore",
			"Niagara",
			"MeshDescription",
			"StaticMeshDescription",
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
			"SlateCore"
		});

		PublicIncludePaths.Add(ModuleDirectory);
	}
}
