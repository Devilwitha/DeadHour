using UnrealBuildTool;

// Dedicated server target. Requires a source build of Unreal Engine.
public class DeadHourServerTarget : TargetRules
{
	public DeadHourServerTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Server;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("DeadHour");
	}
}
