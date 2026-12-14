using UnrealBuildTool;

public class Baseline : ModuleRules
{
    public Baseline(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        bUseUnity = false;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore" });
        PrivateDependencyModuleNames.AddRange(new[] { "ProceduralMeshComponent", "Json", "SlateCore", "PoseSearch", "AnimationCore" });
        RuntimeDependencies.Add("$(ProjectDir)/Content/Player/CourtSteps.opt", StagedFileType.UFS);
        RuntimeDependencies.Add("$(ProjectDir)/Content/Player/Continuous.opt", StagedFileType.UFS);
        RuntimeDependencies.Add("$(ProjectDir)/Content/Player/Rally.opt", StagedFileType.UFS);
        RuntimeDependencies.Add("$(ProjectDir)/Content/Player/Slices.opt", StagedFileType.UFS);
        RuntimeDependencies.Add("$(ProjectDir)/Content/Player/Athlete.skin", StagedFileType.UFS);
        RuntimeDependencies.Add("$(ProjectDir)/Content/Player/Groundstrokes.opt", StagedFileType.UFS);
    }
}
