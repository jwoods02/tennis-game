#include "CourtAnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"

namespace
{
struct FCourtProxy final : FAnimInstanceProxy
{
    using FAnimInstanceProxy::FAnimInstanceProxy;
    UAnimSequence* Library=nullptr;
    FCourtPassage Previous, Current;
    float Weight=1;

    void Extract(FPoseContext& Context,const FCourtPassage& Clip)
    {
        FAnimationPoseData Data(Context);
        Library->GetAnimationPose(Data,FAnimExtractContext(Clip.Time));
        Context.Pose[FCompactPoseBoneIndex(0)]=FTransform(FQuat(FVector::UpVector,Clip.Turn));
    }

    bool Evaluate(FPoseContext& Output) override
    {
        if (!Library)
        {
            Output.ResetToRefPose();
            return true;
        }
        Extract(Output,Current);
        if (Weight<1)
        {
            FPoseContext Other(Output);
            Extract(Other,Previous);
            FAnimationPoseData Target(Output), Source(Other);
            FAnimationRuntime::BlendTwoPosesTogetherInPlace(Target,Source,Weight);
        }
        return true;
    }
};
}

FAnimInstanceProxy* UCourtAnimInstance::CreateAnimInstanceProxy()
{
    return new FCourtProxy(this);
}

void UCourtAnimInstance::Sample(UAnimSequence* Library,FCourtPassage Previous,FCourtPassage Current,float Weight)
{
    auto& Proxy=GetProxyOnGameThread<FCourtProxy>();
    Proxy.Library=Library;
    Proxy.Previous=Previous;
    Proxy.Current=Current;
    Proxy.Weight=Weight;
}
