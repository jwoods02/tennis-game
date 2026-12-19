using UnrealBuildTool;

public class Baseline : ModuleRules
{
    public Baseline(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        bUseUnity = false;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore" });
        PrivateDependencyModuleNames.AddRange(new[] { "ProceduralMeshComponent", "Json", "SlateCore", "AnimationCore", "PoseSearch" });
        if (Target.bBuildEditor)
            PrivateDependencyModuleNames.AddRange(new[] { "MeshDescription", "StaticMeshDescription",
                "SkeletalMeshDescription", "SkeletalMeshUtilitiesCommon" });
        RuntimeDependencies.Add("$(ProjectDir)/Content/Player/Continuous.opt", StagedFileType.UFS);
        RuntimeDependencies.Add("$(ProjectDir)/Content/Player/Rally.opt", StagedFileType.UFS);
        RuntimeDependencies.Add("$(ProjectDir)/Content/Player/Slices.opt", StagedFileType.UFS);
        RuntimeDependencies.Add("$(ProjectDir)/Content/Player/Athlete.skin", StagedFileType.UFS);
    }
}
