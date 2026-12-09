using UnrealBuildTool;

public class DeadHourEditorTarget : TargetRules
{
	public DeadHourEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("DeadHour");
	}
}
