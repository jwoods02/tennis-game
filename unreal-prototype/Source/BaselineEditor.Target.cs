using UnrealBuildTool;

public class BaselineEditorTarget : TargetRules
{
    public BaselineEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("Baseline");
    }
}
