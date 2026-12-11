using UnrealBuildTool;

public class ParagonWorldTarget : TargetRules
{
	public ParagonWorldTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("ParagonWorld");
	}
}
