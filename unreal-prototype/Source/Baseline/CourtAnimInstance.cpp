#include "CourtAnimInstance.h"
#include "Animation/AnimInstanceProxy.h"

namespace
{
struct FCourtProxy final : FAnimInstanceProxy
{
    using FAnimInstanceProxy::FAnimInstanceProxy;
    TArray<FTransform> Local;

    bool Evaluate(FPoseContext& Output) override
    {
        if (Local.IsEmpty()) Output.ResetToRefPose();
        else
        {
            const auto& Bones=Output.Pose.GetBoneContainer();
            for (FCompactPoseBoneIndex I : Output.Pose.ForEachBoneIndex())
                Output.Pose[I]=Local[Bones.MakeMeshPoseIndex(I).GetInt()];
        }
        return true;
    }
};
}

FAnimInstanceProxy* UCourtAnimInstance::CreateAnimInstanceProxy()
{
    return new FCourtProxy(this);
}

void UCourtAnimInstance::Sample(const TArray<FTransform>& Local)
{
    GetProxyOnGameThread<FCourtProxy>().Local=Local;
}
