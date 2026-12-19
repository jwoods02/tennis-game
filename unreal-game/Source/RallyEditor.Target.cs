using UnrealBuildTool;

public class RallyEditorTarget : TargetRules
{
    public RallyEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.AddRange(new[] { "Rally", "StrokeStudio" });
    }
}
