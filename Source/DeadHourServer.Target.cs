using UnrealBuildTool;

// Dedicated server target. Requires a source build of Unreal Engine.
public class DeadHourServerTarget : TargetRules
{
	public DeadHourServerTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Server;
		DefaultBuildSettings = BuildSettingsVersion.V5;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("DeadHour");
	}
}
