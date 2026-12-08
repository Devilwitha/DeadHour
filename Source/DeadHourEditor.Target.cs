using UnrealBuildTool;

public class DeadHourEditorTarget : TargetRules
{
	public DeadHourEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V5;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("DeadHour");
	}
}
