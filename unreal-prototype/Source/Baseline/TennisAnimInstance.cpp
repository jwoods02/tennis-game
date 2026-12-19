#include "TennisAnimInstance.h"
#include "Animation/AnimClassInterface.h"
#include "AnimNodes/AnimNode_PoseSnapshot.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimInstanceProxy.h"
#include "ChooserFunctionLibrary.h"
#include "CourtRig.h"
#include "AthleteRig.h"
#include "PlayerKinematics.h"
#include "PoseSearch/AnimNode_MotionMatching.h"
#include "PoseSearch/AnimNode_PoseSearchHistoryCollector.h"
#include "PoseSearch/PoseSearchDatabase.h"

namespace
{
template<class T> T* GraphNode(UTennisAnimInstance& Instance)
{
    auto* Graph=IAnimClassInterface::GetFromClass(Instance.GetClass());
    for (auto* Node : Graph->GetAnimNodeProperties())
        if (Node->Struct==T::StaticStruct()) return Node->ContainerPtrToValuePtr<T>(&Instance);
    return nullptr;
}

struct FTennisProxy final : FAnimInstanceProxy
{
    using FAnimInstanceProxy::FAnimInstanceProxy;
    Tennis::PlayerSkin::Rig Rig{true};
    Tennis::AthleteRig Athlete;
    TArray<FTransform> Targets,Component;
    TArray<FTransformTrajectorySample> Past;
    FVector Position{};
    double Contact=0, Carry=0, Load=0, Delta=0;
    int Outside=0;
    FVector Anchor{}, Previous[2]{}, Planted[2]{};
    bool Supported[2]{};

    void Ground(int Side)
    {
        using namespace Tennis::PlayerSkin;
        const int Base=SpineCount+Side*LimbCount;
        const int Hip=Rig.Map[Base+Thigh], Shin=Rig.Map[Base+Calf], Foot=Rig.Map[Base+Shoe];
        const FVector Top=Component[Hip].GetLocation(), Pole=Component[Shin].GetLocation();
        auto& Boot=Component[Foot];
        const double Weight=Side==Outside ? Load : 0.;
        if (Weight>0)
        {
            auto Flat=Boot.Rotator();
            Flat.Pitch=FMath::Min(Flat.Pitch,0.);
            Boot.SetRotation(FQuat::Slerp(Boot.GetRotation(),Flat.Quaternion(),Weight));
        }
        const FVector Toe=Boot.TransformVector(FVector(15,0,-13.4657));
        const FVector Heel=Boot.TransformVector(FVector(-6,0,-13.4657));
        const auto Raw=Boot.GetLocation()+Toe+Position;
        const double Speed=FVector::Dist2D(Raw,Previous[Side])/Delta;
        Previous[Side]=Raw;
        const double Floor=-FMath::Min(Toe.Z,Heel.Z);
        const double Lift=Boot.GetLocation().Z-Floor;
        if (Lift>4 || Speed>230 || FVector::Dist2D(Planted[Side],Raw)>12 || Weight>0) Supported[Side]=false;
        if (!Supported[Side] && Lift<2.5 && Speed<90 && Weight==0)
        {
            Supported[Side]=true;
            Planted[Side]=Raw;
        }
        FVector Target=Boot.GetLocation();
        if (Supported[Side])
        {
            const double Pin=1.-FMath::SmoothStep(3.,12.,FVector::Dist2D(Planted[Side],Raw));
            Target=FMath::Lerp(Target,Planted[Side]-Position-Toe,Pin);
            Target.Z=FMath::Lerp(Floor,Boot.GetLocation().Z,FMath::SmoothStep(1.,4.,Lift));
        }
        Target=FMath::Lerp(Target,Anchor-Position-Toe,Weight);
        Target.Z=FMath::Max(Floor,Target.Z);
        if (Boot.GetLocation().Equals(Target,.001)) return;
        const auto Leg=Tennis::BendPoint(Top,Target,Pole,UpperLeg,LowerLeg);
        auto Align=[&](int Index,FVector From,FVector To)
        {
            auto& Joint=Component[Index];
            Joint.SetRotation((FQuat::FindBetweenVectors(From,To)*Joint.GetRotation()).GetNormalized());
        };
        Align(Hip,Pole-Top,Leg.Key-Top);
        Align(Shin,Boot.GetLocation()-Pole,Leg.Value-Leg.Key);
        Component[Shin].SetLocation(Leg.Key);
        Component[Rig.Map[Base+Knee]].SetLocation(Leg.Key);
        Boot.SetLocation(Leg.Value);
    }

    bool Evaluate(FPoseContext& Output) override
    {
        EvaluateAnimationNode(Output);
        if (Delta<=0 || Output.Pose.GetNumBones()!=Rig.Joints.Num()) return true;
        Component.SetNumUninitialized(Rig.Joints.Num());
        for (FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
        {
            const int I=Output.Pose.GetBoneContainer().MakeMeshPoseIndex(Bone).GetInt();
            const auto& J=Rig.Joints[I];
            auto& Local=Output.Pose[Bone];
            if (!I) Local=FTransform::Identity;
            using namespace Tennis::PlayerSkin;
            const int LimbBone=(J.Source-SpineCount)%LimbCount;
            const bool Upper=J.Source<SpineCount ? J.Source!=Pelvis : LimbBone<Socket || LimbBone>=Fingers;
            const double Weight=Upper ? FMath::Max(Contact,Carry) : Contact;
            if (Athlete.Active && Carry>0 && J.Source==Waist)
            {
                const auto& Hip=Component[J.Parent];
                const double Angle=Targets[J.Parent].Rotator().Yaw-Hip.Rotator().Yaw;
                const auto Turn=FQuat(FVector::UpVector,FMath::DegreesToRadians(FMath::Clamp(Angle,-68.,68.)));
                auto Coil=Targets[I];
                Coil.SetRotation(Hip.GetRotation().Inverse()*Turn*Hip.GetRotation()*Coil.GetRotation());
                Local.BlendWith(Coil,Carry);
            }
            else if (I && Weight>0) Local.BlendWith(Targets[I],Weight);
            Component[I]=I ? Local*Component[J.Parent] : Local;
        }
        if (Athlete.Active) Athlete.Fit(Rig,Component);
        else
        {
            Ground(0);
            Ground(1);
        }
        for (FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
        {
            const int I=Output.Pose.GetBoneContainer().MakeMeshPoseIndex(Bone).GetInt();
            if (I) Output.Pose[Bone]=Component[I].GetRelativeTransform(Component[Rig.Joints[I].Parent]);
        }
        return true;
    }
};
}

FAnimInstanceProxy* UTennisAnimInstance::CreateAnimInstanceProxy()
{
    return new FTennisProxy(this);
}

void UTennisAnimInstance::NativeInitializeAnimation()
{
    Super::NativeInitializeAnimation();
    auto& Proxy=GetProxyOnGameThread<FTennisProxy>();
    Proxy.Past.Reset();
    Proxy.Delta=0;
    Stationary=true;
    Sprinting=false;
    ActionWeight=ActionTime=0;
}

void UTennisAnimInstance::Drive(const Tennis::Practice& Game,const Tennis::RecordedRally& Animation,double Delta)
{
    auto& Proxy=GetProxyOnGameThread<FTennisProxy>();
    auto* History=GraphNode<FAnimNode_PoseSearchHistoryCollector>(*this);
    auto* MM=GraphNode<FAnimNode_MotionMatching>(*this);
    check(History && MM && Chooser);
    auto& Past=Proxy.Past;
    const bool Reset=Past.IsEmpty() || FVector::Dist2D(Proxy.Position,Game.Player)>90;
    if (Reset)
    {
        Past.Reset();
        Proxy.Supported[0]=Proxy.Supported[1]=false;
        Proxy.Athlete.Reset();
    }
    Proxy.Position=Game.Player;
    Proxy.Delta=FMath::Max(.001,Delta);
    for (auto& Sample : Past) Sample.TimeInSeconds-=Proxy.Delta;
    while (Past.Num()>1 && Past[1].TimeInSeconds<-.2f) Past.RemoveAt(0,1,EAllowShrinking::No);
    Past.AddDefaulted_GetRef().Position=Game.Player;
    auto& Path=History->TransformTrajectory.Samples;
    Path=Past;
    auto Future=Game;
    for (int I=1;I<=96;++I)
    {
        Future.Move(Future.PreviousStick);
        ++Future.Frame;
        Future.Swing+=Tennis::Step;
        if (Future.Settings.Athletes && (Future.Holding || Future.Committed) && Future.Frame>=Future.HitFrame)
        {
            Future.State=Tennis::Phase::Outgoing;
            Future.Holding=Future.Committed=false;
            Future.Swing=Future.Duration;
            Future.PreviousStick=FVector::ZeroVector;
        }
        if (I%8==0)
        {
            auto& Point=Path.AddDefaulted_GetRef();
            Point.TimeInSeconds=I*Tennis::Step;
            Point.Position=Future.Player;
        }
    }
    const double Speed=Game.Velocity.Size2D();
    const double Peak=FMath::Max(Speed,Future.Velocity.Size2D());
    Stationary=Peak<(Stationary ? 55. : 32.);
    Sprinting=!Stationary && Peak>(Sprinting ? 305. : 390.);
    auto* Database=Cast<UPoseSearchDatabase>(UChooserFunctionLibrary::EvaluateChooser(this,Chooser,UPoseSearchDatabase::StaticClass()));
    check(Database);
    MM->SetDatabaseToSearch(Database,Reset ? EPoseSearchInterruptMode::ForceInterruptAndInvalidateContinuingPose :
        EPoseSearchInterruptMode::InterruptOnDatabaseChangeAndInvalidateContinuingPose);

    const auto Action=Animation.GraphAction();
    ActionTime=Action.Time;
    ActionWeight=Action.Weight;
    auto* Snapshot=Game.Settings.Athletes ? GraphNode<FAnimNode_PoseSnapshot>(*this) : nullptr;
    Proxy.Contact=Snapshot ? 0. : Action.Contact;
    Proxy.Carry=Action.Carry;
    if (Proxy.Contact>0 || Proxy.Carry>0 || (Snapshot && ActionWeight>0))
    {
        const auto& Grip=Animation.Grip;
        const FTransform Handle(FRotationMatrix::MakeFromXY(Grip.Axis,Grip.Face).ToQuat(),Grip.Hand);
        Proxy.Rig.LocalPose(Animation.CurrentBody(),Handle,Proxy.Targets);
        const FVector Origin=Snapshot ? Action.Origin : Game.Player;
        Proxy.Targets[1].AddToTranslation(Proxy.Targets[0].GetLocation()-Origin);
        Proxy.Targets[0]=FTransform::Identity;
        if (Snapshot)
        {
            auto& Pose=Snapshot->Snapshot;
            Pose.LocalTransforms=Proxy.Targets;
            Pose.SkeletalMeshName=GetOwningComponent()->GetSkeletalMeshAsset()->GetFName();
            Pose.bIsValid=true;
        }
    }
    Proxy.Outside=Game.TurnPlant.Side();
    Proxy.Anchor=Action.Brace;
    Proxy.Load=FMath::SmoothStep(-.19,-.095,Game.TurnPlant.Time)*(1.-FMath::SmoothStep(.085,.22,Game.TurnPlant.Time));
    auto& Athlete=Proxy.Athlete;
    Athlete.Active=Game.Settings.Athletes!=nullptr;
    if (Athlete.Active)
    {
        Athlete.Delta=Proxy.Delta;
        Athlete.Position=Proxy.Position;
        Athlete.Speed=Speed;
        Athlete.Carry=1.-FMath::Max(ActionWeight,Action.Carry);
        Athlete.Outside=Proxy.Outside;
        Athlete.Anchor=Proxy.Anchor;
        const double Start=-FMath::Min(Game.TurnPlant.Duration,.27);
        Athlete.Load=Game.TurnPlant.Active() ? FMath::SmoothStep(Start,-.095,Game.TurnPlant.Time)*
            (1.-FMath::SmoothStep(.085,.21,Game.TurnPlant.Time)) : 0.;
        const double T=Game.Motion.PhaseTime(Game);
        Athlete.Shot=Game.Motion.Plan.Valid() ? ActionWeight*FMath::SmoothStep(-.19,-.066,T)*
            (1.-FMath::SmoothStep(.086,.23,T)) : 0.;
    }
}

bool UTennisAnimInstance::Inspect(FString& Database,int& Entries,float& Time)
{
    const auto& Result=GraphNode<FAnimNode_MotionMatching>(*this)->GetMotionMatchingState().SearchResult;
    const auto* History=GraphNode<FAnimNode_PoseSearchHistoryCollector>(*this)->GetPoseHistoryPtr();
    Entries=History ? History->GetNumEntries() : 0;
    Database=GetNameSafe(Result.SelectedDatabase);
    Time=Result.SelectedTime;
    return Result.SelectedAnim && FMath::IsFinite(Time) && Entries>0;
}
