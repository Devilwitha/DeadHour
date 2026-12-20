using UnrealBuildTool;

public class DeadHour : ModuleRules
{
	public DeadHour(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicIncludePaths.Add(ModuleDirectory + "/Public");
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "AIModule", "DeveloperSettings", "Niagara", "Slate", "SlateCore", "ApplicationCore", "PhysicsCore"
		});
		// loading screen while a map (and its generated city) loads
		PrivateDependencyModuleNames.Add("MoviePlayer");
		// the host's LAN address on the HUD, for friends to join
		PrivateDependencyModuleNames.Add("Sockets");
	}
}
