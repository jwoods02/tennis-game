#include "BaselineGameMode.h"
#include "Athlete.h"
#include "Components/PoseableMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/PackageName.h"

namespace
{
using V=FVector;
using Q=FQuat;
Q Turn(double Angle) { return FRotator(0,Angle,0).Quaternion(); }
Q Aim(V From,V To) { return Q::FindBetweenNormals(From.GetSafeNormal(),To.GetSafeNormal()); }
}

void ABaselineGameMode::InitRig()
{
#if WITH_EDITOR
    if (!FPackageName::MountPointExists(TEXT("/AnimGenOffline/")))
        FPackageName::RegisterMountPoint(TEXT("/AnimGenOffline/"),
            FPaths::EnginePluginsDir()/TEXT("Experimental/Animation/AnimGenOffline/Content/"));
    auto* Mesh=LoadObject<USkeletalMesh>(nullptr,
        TEXT("/AnimGenOffline/Characters/UE4_Mannequin/Meshes/SKM_UE4_Mannequin.SKM_UE4_Mannequin"));
    if (!Mesh)
    {
        UE_LOG(LogTemp,Error,TEXT("Missing AnimGenOffline mannequin"));
        if (ReviewFrame>=0) FPlatformMisc::RequestExit(false);
        return;
    }
    Rig=NewObject<UPoseableMeshComponent>(this);
    Rig->SetupAttachment(RootComponent);
    Rig->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Rig->SetSkinnedAssetAndUpdate(Mesh);
    Rig->RegisterComponent();
    const auto& Skeleton=Mesh->GetRefSkeleton();
    BindPose=Skeleton.GetRefBonePose();
    BindPose[0].SetRotation(Turn(-90)*BindPose[0].GetRotation());
    for (int i=1;i<BindPose.Num();++i)
    {
        BindPose[i]*=BindPose[Skeleton.GetParentIndex(i)];
    }
    UE_LOG(LogTemp,Display,TEXT("Rig loaded: %d bones"),BindPose.Num());
    UE_LOG(LogTemp,Display,TEXT("Scale: mannequin reference bounds %.1f cm, ball %.2f cm, racket %.1f cm"),
        Mesh->GetImportedBounds().GetBox().GetSize().Z,2*Tennis::BallRadius,Tennis::Racquet::Length);
#endif
}

void ABaselineGameMode::DrawAthlete(const Tennis::Pose& P,bool Far)
{
    auto* Mesh=Far ? FarRig.Get() : Rig.Get();
    auto& State=Far ? Match.Opponent : Game;
    auto& Prior=History[int(Far)];
    const bool ContinuePose=bRally ? Prior.Valid : ReviewFrame%60!=0;
    const bool Enabled=Mesh && Mesh->IsVisible();
    auto& Geometry=Far ? *FarMesh : *AthleteMesh;
    const Q CourtTurn=Far ? Turn(180) : Q::Identity;
    if (Enabled)
    {
        // A rigid transform gives temporal rendering the racket's previous position.
        const Q Rotation=FRotationMatrix::MakeFromXZ(P.Axis,P.Face).ToQuat();
        Geometry.SetWorldLocationAndRotation(CourtTurn.RotateVector(P.Hands[1]),CourtTurn*Rotation);
        if (!Geometry.GetNumSections())
        {
            Tennis::Pose LocalRacket=P;
            LocalRacket.Hands[1]=V::ZeroVector;
            LocalRacket.Axis=V::ForwardVector;
            LocalRacket.Face=V::UpVector;
            LocalRacket.Racket=LocalRacket.Axis*Tennis::Racquet::PalmToCenter;
            Tennis::DrawPlayer(Geometry,State,LocalRacket,true);
        }
    }
    else
    {
        Geometry.SetWorldLocationAndRotation(V::ZeroVector,CourtTurn);
        Tennis::DrawPlayer(Geometry,State,P,false);
    }
    if (!Enabled) return;
    const auto& Skeleton=Mesh->GetSkinnedAsset()->GetRefSkeleton();
    auto Id=[&](FName Name){ return Skeleton.FindBoneIndex(Name); };
    auto Rest=[&](int Index){ return BindPose[Index].GetLocation(); };
    TArray<FTransform,TInlineAllocator<128>> Global;
    TBitArray<TInlineAllocator<4>> Driven(false,BindPose.Num());
    Global.Append(BindPose);
    const int Pelvis=Id(TEXT("pelvis"));
    Mesh->SetWorldLocation(Far ? -State.Player : State.Player);
    auto Place=[&](int Index,V Position,Q Rotation)
    {
        Driven[Index]=true;
        Global[Index].SetLocation(Position-State.Player);
        Global[Index].SetRotation(Rotation*BindPose[Index].GetRotation());
    };
    const Q Hips=Turn(P.Hips);
    V Center=P.Hip;
    for (int i=0;i<2;++i)
    {
        const int Thigh=Id(i ? TEXT("thigh_r") : TEXT("thigh_l"));
        const V Knee=Rest(Id(i ? TEXT("calf_r") : TEXT("calf_l")));
        const V Foot=Rest(Id(i ? TEXT("foot_r") : TEXT("foot_l")));
        const V Socket=Hips.RotateVector(Rest(Thigh)-Rest(Pelvis));
        const double Length=V::Dist(Rest(Thigh),Knee)+V::Dist(Knee,Foot)-(bHybrid ? 2. : .1);
        const double Span=V::DistSquared2D(Center+Socket,P.Ankles[i]);
        Center.Z=FMath::Min(Center.Z,P.Ankles[i].Z-8+Foot.Z-Socket.Z+
            FMath::Sqrt(FMath::Max(0.,Length*Length-Span)));
    }
    if (bHybrid)
    {
        if (ContinuePose) Center.Z=FMath::Min(Center.Z,Prior.LastPelvisHeight+1.8);
        Prior.LastPelvisHeight=Center.Z;
    }
    Place(Pelvis,Center,Hips);
    const V Spine=P.Chest-P.Hip;
    const Q Lean=Aim(V::UpVector,Spine);
    const Q Chest=Lean*Turn(P.Turn);
    const int Top=Id(TEXT("spine_03"));
    const V Back=Rest(Top)-Rest(Pelvis);
    for (FName Name : {FName("spine_01"),FName("spine_02"),FName("spine_03")})
    {
        const int Index=Id(Name);
        const double Alpha=(Rest(Index).Z-Rest(Pelvis).Z)/Back.Z;
        Place(Index,FMath::Lerp(Center,P.Hip,Alpha)+Lean.RotateVector(Rest(Index)-Rest(Pelvis)),Q::Slerp(Hips,Chest,Alpha));
    }
    for (FName Name : {FName("neck_01"),FName("head")})
    {
        const int Index=Id(Name);
        Place(Index,P.Hip+Lean.RotateVector(Rest(Index)-Rest(Pelvis)),Turn(P.Look));
    }
    auto Limb=[&](int A,int B,int C,V Start,V Target,V Pole,Q EndRotation,int Arm=-1)
    {
        const V AB=Rest(B)-Rest(A), BC=Rest(C)-Rest(B);
        const double L=AB.Size(), M=BC.Size();
        const V Direction=(Target-Start).GetSafeNormal();
        const double D=FMath::Clamp((Target-Start).Size(),FMath::Abs(L-M)+.01,L+M-.01);
        const double X=(L*L-M*M+D*D)/(2*D);
        const V Joint=Start+Direction*X+V::VectorPlaneProject(Pole-Start,Direction).GetSafeNormal()*
            FMath::Sqrt(FMath::Max(0.,L*L-X*X));
        const V End=Start+Direction*D;
        auto Orient=[&](int Segment,V Bind,V Current)
        {
            if (!bHybrid || Arm<0) return Aim(Bind,Current);
            // A shortest arc from the bind pose can reverse roll near 180 degrees.
            Q& Rotation=Prior.ArmRotation[Arm][Segment];
            if (!ContinuePose) Rotation=Aim(Bind,Current);
            else Rotation=Aim(Rotation.RotateVector(Bind),Current)*Rotation;
            Rotation.Normalize();
            return Rotation;
        };
        Place(A,Start,Orient(0,AB,Joint-Start));
        Place(B,Joint,Orient(1,BC,End-Joint));
        Place(C,End,EndRotation);
        return End;
    };
    for (int i=0;i<2;++i)
    {
        auto Bone=[&](const TCHAR* Base){ return Id(FName(*(FString(Base)+(i ? TEXT("_r") : TEXT("_l"))))); };
        const int Thigh=Bone(TEXT("thigh")),Foot=Bone(TEXT("foot"));
        const V Hip=Center+Hips.RotateVector(Rest(Thigh)-Rest(Pelvis));
        const V Ankle=P.Ankles[i]+V::UpVector*(Rest(Foot).Z-8);
        const int Calf=Bone(TEXT("calf"));
        const V KneePole=bHybrid ? Hip+Turn(State.Feet[i].Yaw*.68+P.Hips*.32).GetForwardVector()*45 : P.Knees[i];
        Limb(Thigh,Calf,Foot,Hip,Ankle,KneePole,Turn(State.Feet[i].Yaw));
        const int Clavicle=Bone(TEXT("clavicle")),Upper=Bone(TEXT("upperarm")),Hand=Bone(TEXT("hand"));
        const V Collar=P.Hip+Lean.RotateVector(Back)+Chest.RotateVector(Rest(Clavicle)-Rest(Top));
        Place(Clavicle,Collar,Aim(Rest(Upper)-Rest(Clavicle),P.Shoulders[i]-Collar));
        const V Fingers=Rest(Bone(TEXT("middle_01")))-Rest(Hand);
        const V Across=Rest(Bone(TEXT("index_01")))-Rest(Bone(TEXT("pinky_01")));
        const V Reach=(P.Hands[i]-P.Elbows[i]).GetSafeNormal();
        const bool Holding=i || V::Dist(P.Hands[0],P.Hands[1]+P.Axis*8)<1.;
        Q Wrist=Holding ? FRotationMatrix::MakeFromYX(P.Axis,Reach).ToQuat()*
            FRotationMatrix::MakeFromYX(Across,Fingers).ToQuat().Inverse() : Aim(Fingers,Reach);
        if (bHybrid)
        {
            if (ContinuePose)
            {
                const Q Previous=Prior.LastWrist[i];
                if (Holding)
                {
                    const Q Aligned=Aim(Previous.RotateVector(Across),P.Axis)*Previous;
                    Wrist=Q::Slerp(Aligned,Wrist,FMath::Min(1.,.32/FMath::Max(.001,Aligned.AngularDistance(Wrist))));
                }
                else Wrist=Q::Slerp(Previous,Wrist,.35);
            }
            Prior.LastWrist[i]=Wrist;
        }
        const V Curl=(Across^Fingers).GetSafeNormal()*(i ? -1. : 1.);
        const V Palm=Wrist.RotateVector(Fingers*.85+Curl*(Holding ? 2.7 : 0.));
        const V End=Limb(Upper,Bone(TEXT("lowerarm")),Hand,P.Shoulders[i],P.Hands[i]-Palm,P.Elbows[i],Wrist,i);
        if (Holding)
        {
            for (const TCHAR* Finger : {TEXT("index"),TEXT("middle"),TEXT("ring"),TEXT("pinky")})
            {
                int Parent=Hand;
                const double Angles[]={58,134,185};
                for (int j=0;j<3;++j)
                {
                    const int Joint=Bone(*FString::Printf(TEXT("%s_0%d"),Finger,j+1));
                    const V Position=Global[Parent].TransformPosition(Skeleton.GetRefBonePose()[Joint].GetLocation());
                    const Q Bend(Across.GetSafeNormal(),FMath::DegreesToRadians(Angles[j]*(i ? -1. : 1.)));
                    Place(Joint,State.Player+Position,Wrist*Bend);
                    Parent=Joint;
                }
            }
            const int Thumb=Bone(TEXT("thumb_01"));
            const V Base=End+Wrist.RotateVector(Rest(Thumb)-Rest(Hand));
            const V Tip=Rest(Bone(TEXT("thumb_03")))-Rest(Thumb);
            Place(Thumb,Base,Aim(Wrist.RotateVector(Tip),P.Hands[i]+P.Axis*2-Base)*Wrist);
        }
        if (ReviewFrame>=0 && ReviewFrame%60==30)
            UE_LOG(LogTemp,Display,TEXT("Rig palm %d error %.2f cm"),i,V::Dist(End+Palm,P.Hands[i]));
        if (ReviewFrame>=0 && FParse::Param(FCommandLine::Get(),TEXT("HybridReview")))
        {
            FString Sample;
            auto Vector=[&](V Value){ Sample+=FString::Printf(TEXT(" %.5f %.5f %.5f"),Value.X,Value.Y,Value.Z); };
            for (int Index : {Thigh,Calf,Foot,Upper,Bone(TEXT("lowerarm")),Hand})
            {
                Vector(Global[Index].GetLocation()+Game.Player);
                const Q Rot=Global[Index].GetRotation();
                Vector(V(Rot.X,Rot.Y,Rot.Z));
                Sample+=FString::Printf(TEXT(" %.6f"),Rot.W);
            }
            Vector(P.Axis);
            Vector(P.Face);
            UE_LOG(LogTemp,Display,TEXT("MotionSample %d %d %.3f%s"),ReviewFrame,i,Game.Feet[i].At.Z,*Sample);
        }
    }
    // Uncontrolled bones inherit the animated parent, not its bind transform.
    auto& Local=Mesh->BoneSpaceTransforms;
    Local[0]=Global[0];
    for (int i=1;i<Global.Num();++i)
    {
        const int Parent=Skeleton.GetParentIndex(i);
        Local[i]=Driven[i] ? Global[i].GetRelativeTransform(Global[Parent]) : Skeleton.GetRefBonePose()[i];
    }
    Mesh->MarkRefreshTransformDirty();
    Mesh->RefreshBoneTransforms();
}
