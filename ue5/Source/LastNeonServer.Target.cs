using UnrealBuildTool;
using System.Collections.Generic;

// Serwer dedykowany Last Neon: ten sam moduł gry, bez renderingu i UI.
// Budowanie: UnrealBuildTool LastNeonServer <Platforma> Development
// Uruchomienie: LastNeonServer /Game/Maps/L_Poland_MetaUniversum -log -NeonCore=http://127.0.0.1:8777
// Szczegóły: docs/MULTIPLAYER.md
public class LastNeonServerTarget : TargetRules
{
	public LastNeonServerTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Server;
		DefaultBuildSettings = BuildSettingsVersion.V5;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("LastNeon");
	}
}
