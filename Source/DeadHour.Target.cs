using UnrealBuildTool;

public class DeadHourTarget : TargetRules
{
	public DeadHourTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V5;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("DeadHour");
	}
}
