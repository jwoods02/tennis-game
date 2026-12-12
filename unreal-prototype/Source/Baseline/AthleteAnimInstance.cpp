#include "AthleteAnimInstance.h"
#include "Animation/AnimInstanceProxy.h"

namespace
{
struct FAthleteProxy final : FAnimInstanceProxy
{
    explicit FAthleteProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}
    TArray<FTransform> Local;

    virtual bool Evaluate(FPoseContext& Output) override
    {
        Output.ResetToRefPose();
        const auto& Bones=Output.Pose.GetBoneContainer();
        for (const auto Bone : Output.Pose.ForEachBoneIndex())
        {
            const int Index=Bones.MakeMeshPoseIndex(Bone).GetInt();
            if (Local.IsValidIndex(Index)) Output.Pose[Bone]=Local[Index];
        }
        return true;
    }
};
}

FAnimInstanceProxy* UAthleteAnimInstance::CreateAnimInstanceProxy()
{
    return new FAthleteProxy(this);
}

void UAthleteAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy)
{
    delete static_cast<FAthleteProxy*>(Proxy);
}

void UAthleteAnimInstance::SubmitPose(TArray<FTransform>&& Local)
{
    GetProxyOnGameThread<FAthleteProxy>().Local=MoveTemp(Local);
}
