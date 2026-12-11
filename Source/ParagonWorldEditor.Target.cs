using UnrealBuildTool;

public class ParagonWorldEditorTarget : TargetRules
{
	public ParagonWorldEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("ParagonWorld");
	}
}
