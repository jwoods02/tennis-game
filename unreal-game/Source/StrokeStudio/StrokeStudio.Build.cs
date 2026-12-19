using UnrealBuildTool;

public class StrokeStudio : ModuleRules
{
    public StrokeStudio(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "Rally", "Slate", "SlateCore",
            "UnrealEd", "LevelEditor", "PythonScriptPlugin", "ToolMenus"
        });
    }
}
