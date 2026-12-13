using UnrealBuildTool;
using System.Collections.Generic;

public class LastNeonEditorTarget : TargetRules
{
	public LastNeonEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V5;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("LastNeon");
	}
}
