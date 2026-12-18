#include "CourtAnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "PlayerKinematics.h"

namespace
{
struct FCourtProxy final : FAnimInstanceProxy
{
    using FAnimInstanceProxy::FAnimInstanceProxy;
    UAnimSequence* Library=nullptr;
    FCourtPassage Previous, Current;
    float Weight=1;
    FCourtStance Stance;

    void Plant(FCompactPose& Pose) const
    {
        const auto Bone=[&](FName Name)
        {
            const auto& Bones=Pose.GetBoneContainer();
            return Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetReferenceSkeleton().FindBoneIndex(Name)));
        };
        const auto Pelvis=Bone(TEXT("pelvis"));
        const auto Waist=Bone(TEXT("waist"));
        const auto Root=FCompactPoseBoneIndex(0);
        FTransform Hip=Pose[Pelvis]*Pose[Root];
        const auto Lean=Hip.InverseTransformVector(Stance.Lean);
        const FQuat Tilt=FQuat(FVector(-Lean.Y,Lean.X,0).GetSafeNormal(UE_SMALL_NUMBER,FVector::RightVector),Lean.Size()*.24);
        Pose[Waist].SetRotation(Tilt*Pose[Waist].GetRotation());
        const FCompactPoseBoneIndex Feet[]={Bone(TEXT("foot_l")),Bone(TEXT("foot_r"))};
        const double Captured=Hip.GetLocation().Z;
        const double Athletic=82.+(Captured-86.)*.18-Stance.Bounce*2.5;
        double Height=FMath::Lerp(FMath::Clamp(Captured,79.,84.),Athletic,Stance.Run);
        Height=FMath::Lerp(Height,70.,Stance.Load);
        for (int I=0;I<2;++I)
        {
            const auto Leg=Pose.GetParentBoneIndex(Pose.GetParentBoneIndex(Feet[I]));
            const FVector Top=(Pose[Leg]*Hip).GetLocation();
            const FVector Target=Stance.Ankle[I].GetLocation();
            const double Rise=FMath::Sqrt(FMath::Max(0.,FMath::Square(82.)-FVector::DistSquared2D(Top,Target)));
            Height=FMath::Min(Height,Target.Z+Rise+Hip.GetLocation().Z-Top.Z);
        }
        Hip.SetLocation(FVector(0,0,FMath::Max(Height,66.)));
        Pose[Pelvis]=Hip.GetRelativeTransform(Pose[Root]);
        for (int I=0;I<2;++I)
        {
            const auto Foot=Feet[I], Shin=Pose.GetParentBoneIndex(Foot), Leg=Pose.GetParentBoneIndex(Shin);
            const auto Fold=Bone(I ? TEXT("fold_r") : TEXT("fold_l"));
            const auto Knee=Bone(I ? TEXT("knee_r") : TEXT("knee_l"));
            const auto Top=(Pose[Leg]*Hip).GetLocation();
            const auto& Target=Stance.Ankle[I];
            const FVector Guide=Top+(Target.GetRotation().GetAxisX()+Hip.GetRotation().GetAxisX())*32.;
            const auto Bend=Tennis::BendPoint(Top,Target.GetLocation(),Guide,42.572,40.197);
            auto Aim=[](FQuat Frame,FVector Direction)
            {
                return FQuat::FindBetweenNormals(-Frame.GetAxisZ(),Direction.GetSafeNormal())*Frame;
            };
            const FTransform Thigh(Aim(Hip.GetRotation(),Bend.Key-Top),Top);
            const FTransform Calf(Aim(Thigh.GetRotation(),Bend.Value-Bend.Key),Bend.Key);
            Pose[Leg]=Thigh.GetRelativeTransform(Hip);
            Pose[Shin]=Calf.GetRelativeTransform(Thigh);
            Pose[Fold].SetRotation(FQuat::Slerp(FQuat::Identity,Pose[Leg].GetRotation(),.5));
            Pose[Knee].SetRotation(FQuat::Slerp(FQuat::Identity,Pose[Shin].GetRotation(),.5));
            Pose[Foot]=FTransform(Target.GetRotation(),Bend.Value).GetRelativeTransform(Calf);
        }
    }

    void Extract(FPoseContext& Context,const FCourtPassage& Clip)
    {
        FAnimationPoseData Data(Context);
        Library->GetAnimationPose(Data,FAnimExtractContext(Clip.Time));
        const auto& Bones=Context.Pose.GetBoneContainer();
        const auto Index=Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetReferenceSkeleton().FindBoneIndex(TEXT("pelvis"))));
        auto& Hip=Context.Pose[Index];
        auto Facing=Hip.Rotator();
        const double Recorded=FRotator::NormalizeAxis(Facing.Yaw+FMath::RadiansToDegrees(Clip.Turn));
        Facing.Yaw=Stance.Facing+FMath::Clamp(Recorded-Stance.Facing,-32.,32.)*.35;
        Hip.SetRotation(Facing.Quaternion());
        Context.Pose[FCompactPoseBoneIndex(0)]=FTransform::Identity;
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
        Plant(Output.Pose);
        return true;
    }
};
}

FAnimInstanceProxy* UCourtAnimInstance::CreateAnimInstanceProxy()
{
    return new FCourtProxy(this);
}

void UCourtAnimInstance::Sample(UAnimSequence* Library,FCourtPassage Previous,FCourtPassage Current,float Weight,const FCourtStance& Stance)
{
    auto& Proxy=GetProxyOnGameThread<FCourtProxy>();
    Proxy.Library=Library;
    Proxy.Previous=Previous;
    Proxy.Current=Current;
    Proxy.Weight=Weight;
    Proxy.Stance=Stance;
}
