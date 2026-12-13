#include "BaselineGameMode.h"
#include "ArmControl.h"
#include "PlayerKinematics.h"
#include "Grasp.h"
#include "Athlete.h"
#include "AthleteSurface.h"
#include "Skin.h"
#include "Components/SkeletalMeshComponent.h"
#include "AthleteAnimInstance.h"
#include "ProceduralMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/PackageName.h"

namespace
{
using V=FVector;
using Q=FQuat;
Q Turn(double Angle) { return FRotator(0,Angle,0).Quaternion(); }
Q Aim(V From,V To) { return Q::FindBetweenNormals(From.GetSafeNormal(),To.GetSafeNormal()); }

V GripDirection(const Tennis::Pose& P,bool Right)
{
    // The palm normal is perpendicular to the knuckle line and the wrist-to-finger axis.
    // Keep the palm on the same part of the handle through the drop and contact.
    return Q(P.Axis,FMath::DegreesToRadians(Right ? P.GripRoll : P.TopRoll)).RotateVector(P.Face);
}
}

USkeletalMeshComponent* ABaselineGameMode::CreateAthlete(USkeletalMesh* Mesh,bool Far)
{
    auto* Body=NewObject<USkeletalMeshComponent>(this);
    Body->SetupAttachment(RootComponent);
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->SetSkeletalMesh(Mesh);
    Body->SetAnimInstanceClass(UAthleteAnimInstance::StaticClass());
    Body->SetHiddenInGame(true);
    if (Far) Body->SetRelativeRotation(FRotator(0,180,0));
    Body->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    Body->PrimaryComponentTick.TickGroup=TG_PostPhysics;
    Body->PrimaryComponentTick.EndTickGroup=TG_PostUpdateWork;
    Body->AddTickPrerequisiteActor(this);
    Body->RegisterComponent();
    if (bDemo)
    {
        Body->RegisterOnBoneTransformsFinalizedDelegate(FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateWeakLambda(this,[this,Body,Far]()
        {
            auto& Expected=ExpectedPose[int(Far)];
            if (!Expected.Num()) return;
            const auto& Actual=Body->GetComponentSpaceTransforms();
            for (int i : {PelvisBone,Limbs[0].Calf,Limbs[1].Calf,Limbs[0].Foot,Limbs[1].Foot,Limbs[0].Hand,Limbs[1].Hand})
                if (!Actual.IsValidIndex(i) || !Actual[i].Equals(Expected[i],.01))
                    UE_LOG(LogTemp,Error,TEXT("Animation mismatch far=%d bone=%d"),int(Far),i);
            if (++Evaluations[int(Far)]==1)
                UE_LOG(LogTemp,Display,TEXT("Evaluated athlete far=%d"),int(Far));
            if (bDemo && bFixedFrames)
            {
                const auto& State=Far ? Match.Opponent : Game;
                const auto& Drive=Motion[int(Far)];
                if (Drive.Frame>=0 && Drive.Frame<1)
                {
                    UE_LOG(LogTemp,Display,TEXT("Stance %d %d %d"),Evaluations[int(Far)],int(Far),int(Drive.StepThrough));
                    UE_LOG(LogTemp,Display,TEXT("Pressure %d %d %.3f %.3f %.3f"),Evaluations[int(Far)],int(Far),
                        Drive.Stretch,Drive.Jam,Drive.Defend);
                }
                const V Pelvis=Actual[PelvisBone].GetLocation()+State.Player;
                UE_LOG(LogTemp,Display,TEXT("DrivePose %d %d %d %d %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f"),
                    Evaluations[int(Far)],Game.FeedNumber,int(Far),Drive.Wing,Drive.Frame,Drive.Height,
                    Pelvis.X,Pelvis.Y,Pelvis.Z,Drive.Hips,Drive.Turn,State.Player.X,State.Player.Y,Drive.Split,Drive.Shoes[0].Heel,Drive.Shoes[1].Heel);
                UE_LOG(LogTemp,Display,TEXT("DriveFoot %d %d %.4f %.4f"),Evaluations[int(Far)],int(Far),Drive.Shoes[0].Yaw,Drive.Shoes[1].Yaw);
                auto Orientation=[&](int Bone)
                {
                    return (Actual[Bone].GetRotation()*BindPose[Bone].GetRotation().Inverse()).Rotator();
                };
                const FRotator Look=Orientation(HeadBones[1]);
                UE_LOG(LogTemp,Display,TEXT("DriveHead %d %d %.4f %.4f %.4f"),Evaluations[int(Far)],int(Far),
                    Look.Yaw,Look.Pitch,Orientation(SpineBones[2]).Yaw);
                for (int Leg=0;Leg<2;++Leg)
                {
                    const auto& Calf=Actual[Limbs[Leg].Calf];
                    const V Knee=Calf.GetLocation()+State.Player;
                    const V Foot=Actual[Limbs[Leg].Foot].GetLocation()+State.Player;
                    const Q Rotation=Calf.GetRotation();
                    const bool Pivot=Drive.Shoes[Leg].Heel>0 || Drive.Split>0;
                    const double Progress=Pivot ? 0. : Drive.Shoes[Leg].Progress;
                    UE_LOG(LogTemp,Display,TEXT("RallyLeg %d %d %d %d %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.6f %.6f %.6f %.6f"),
                        Evaluations[int(Far)],Game.FeedNumber,int(Far),Leg,Progress,
                        Knee.X,Knee.Y,Knee.Z,Foot.X,Foot.Y,Foot.Z,Rotation.X,Rotation.Y,Rotation.Z,Rotation.W);
                }
            }
            Expected.Reset();
        }));
    }
    return Body;
}

bool ABaselineGameMode::InitRig()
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
        return false;
    }
    const auto& Skeleton=Mesh->GetRefSkeleton();
    bool Valid=true;
    auto Find=[&](const FString& Name)
    {
        const int Index=Skeleton.FindBoneIndex(FName(*Name));
        if (Index<=0)
        {
            UE_LOG(LogTemp,Warning,TEXT("Missing athlete bone %s"),*Name);
            Valid=false;
        }
        return Index;
    };
    PelvisBone=Find(TEXT("pelvis"));
    for (int j=0;j<3;++j) SpineBones[j]=Find(FString::Printf(TEXT("spine_0%d"),j+1));
    HeadBones[0]=Find(TEXT("neck_01"));
    HeadBones[1]=Find(TEXT("head"));
    for (int i=0;i<2;++i)
    {
        auto Bone=[&](FString Name){ return Find(Name+(i ? TEXT("_r") : TEXT("_l"))); };
        auto& L=Limbs[i];
        L.Thigh=Bone(TEXT("thigh"));
        L.Calf=Bone(TEXT("calf"));
        L.Foot=Bone(TEXT("foot"));
        L.Clavicle=Bone(TEXT("clavicle"));
        L.Upper=Bone(TEXT("upperarm"));
        L.Lower=Bone(TEXT("lowerarm"));
        L.Hand=Bone(TEXT("hand"));
        L.Thumb=Bone(TEXT("thumb_01"));
        L.ThumbMiddle=Bone(TEXT("thumb_02"));
        L.ThumbTip=Bone(TEXT("thumb_03"));
        const TCHAR* Names[]={TEXT("index"),TEXT("middle"),TEXT("ring"),TEXT("pinky")};
        for (int f=0;f<4;++f)
            for (int j=0;j<3;++j)
                L.Fingers[f][j]=Bone(FString::Printf(TEXT("%s_0%d"),Names[f],j+1));
    }
    if (!Valid) return false;
    Rig=CreateAthlete(Mesh,false);
    FarRig=CreateAthlete(Mesh,true);
    BindPose=Skeleton.GetRefBonePose();
    BindPose[0].SetRotation(Turn(-90)*BindPose[0].GetRotation());
    for (int i=1;i<BindPose.Num();++i)
    {
        BindPose[i]*=BindPose[Skeleton.GetParentIndex(i)];
    }
    UE_LOG(LogTemp,Display,TEXT("Rig loaded: %d bones"),BindPose.Num());
    UE_LOG(LogTemp,Display,TEXT("Scale: mannequin reference bounds %.1f cm, ball %.2f cm, racket %.1f cm"),
        Mesh->GetImportedBounds().GetBox().GetSize().Z,2*Tennis::BallRadius,Tennis::Racquet::Length);
    return true;
#else
    return false;
#endif
}

void ABaselineGameMode::DrawAthlete(const Tennis::Pose& P,bool Far)
{
    auto* Mesh=Far ? FarRig.Get() : Rig.Get();
    auto& State=Far ? Match.Opponent : Game;
    auto& Prior=History[int(Far)];
    const bool ContinuePose=Prior.Valid;
    const auto& Skeleton=Mesh->GetSkinnedAsset()->GetRefSkeleton();
    auto Rest=[&](int Index){ return BindPose[Index].GetLocation(); };
    TArray<FTransform,TInlineAllocator<128>> Global;
    TBitArray<TInlineAllocator<4>> Driven(false,BindPose.Num());
    Global.Append(BindPose);
    const int Pelvis=PelvisBone;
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
        const int Thigh=Limbs[i].Thigh;
        const V Knee=Rest(Limbs[i].Calf);
        const V Foot=Rest(Limbs[i].Foot);
        const V Socket=Hips.RotateVector(Rest(Thigh)-Rest(Pelvis));
        const double Length=V::Dist(Rest(Thigh),Knee)+V::Dist(Knee,Foot)-2.;
        const double Span=V::DistSquared2D(Center+Socket,P.Ankles[i]);
        Center.Z=FMath::Min(Center.Z,P.Ankles[i].Z-8+Foot.Z-Socket.Z+
            FMath::Sqrt(FMath::Max(0.,Length*Length-Span)));
    }
    Place(Pelvis,Center,Hips);
    const V Spine=P.Chest-P.Hip;
    const Q Lean=Aim(V::UpVector,Spine);
    const Q Chest=Lean*Turn(P.Turn);
    const int Top=SpineBones[2];
    const V Back=Rest(Top)-Rest(Pelvis);
    for (int Index : SpineBones)
    {
        const double Alpha=(Rest(Index).Z-Rest(Pelvis).Z)/Back.Z;
        Place(Index,FMath::Lerp(Center,Center,Alpha)+Lean.RotateVector(Rest(Index)-Rest(Pelvis)),Q::Slerp(Hips,Chest,Alpha));
    }
    for (int Index : HeadBones)
    {
        Place(Index,Center+Lean.RotateVector(Rest(Index)-Rest(Pelvis)),FRotator(P.LookPitch,P.Look,0).Quaternion());
    }
    using Tennis::BendPoint;
    auto Limb=[&](int A,int B,int C,V Start,V Target,V Pole,Q EndRotation,int Arm=-1)
    {
        const V AB=Rest(B)-Rest(A), BC=Rest(C)-Rest(B);
        const double L=AB.Size(), M=BC.Size();
        const auto [Joint,End]=BendPoint(Start,Target,Pole,L,M);
        auto Orient=[&](int Segment,V Bind,V Current)
        {
            if (Arm<0) return Aim(Bind,Current);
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
        const auto& L=Limbs[i];
        const int Thigh=L.Thigh,Foot=L.Foot;
        const V Hip=Center+Hips.RotateVector(Rest(Thigh)-Rest(Pelvis));
        const V Ankle=P.Ankles[i]+V::UpVector*(Rest(Foot).Z-8);
        const int Calf=L.Calf;
        Limb(Thigh,Calf,Foot,Hip,Ankle,P.Knees[i],FRotator(-P.Heel[i],P.FootYaw[i],0).Quaternion());
        const int Clavicle=L.Clavicle,Upper=L.Upper,Hand=L.Hand;
        const V Collar=Center+Lean.RotateVector(Back)+Chest.RotateVector(Rest(Clavicle)-Rest(Top));
        const V Fingers=Rest(L.Fingers[1][0])-Rest(Hand);
        const V Across=Rest(L.Fingers[0][0])-Rest(L.Fingers[3][0]);
        const V Reach=(P.Hands[i]-P.Elbows[i]).GetSafeNormal();
        const double Grip=i ? 1. : P.SupportGrip;
        const V KnuckleDirection=GripDirection(P,i!=0);
        const V Curl=(Across^Fingers).GetSafeNormal()*(i ? -1. : 1.);
        const double Fit=i ? 1. : P.Capture*Grip;
        const V Handle=Across.RotateAngleAxis(i ? FMath::Lerp(-14.,P.GripDiagonal,Fit) : P.TopDiagonal,Curl);
        const Q Closed=FRotationMatrix::MakeFromYX(P.Axis,KnuckleDirection).ToQuat()*
            FRotationMatrix::MakeFromYX(Handle,Fingers).ToQuat().Inverse();
        Q Wrist=Q::Slerp(Aim(Fingers,Reach),Closed,Grip);
        V Shoulder=P.Shoulders[i]+(Center-P.Hip);
        auto ElbowGuide=[&](){
            return P.Elbows[i];
        };
        const double Dt=FMath::Clamp(State.Time-Prior.PoseTime,0.,.12);
        auto Hinge=[&](V Line,V Destination)
        {
            V Pole=V::VectorPlaneProject(ElbowGuide()-Shoulder,Line).GetSafeNormal();
            if (P.Capture>0)
            {
                const V Target=V::VectorPlaneProject(P.ArmPlane[i],Line).GetSafeNormal();
                const double Twist=FMath::Atan2((Pole^Target)|Line,Pole|Target);
                Pole=Q(Line,Twist*P.Capture).RotateVector(Pole);
            }
            const bool Coupled=i || Grip>=.98;
            const bool HasPrior=ContinuePose && !Prior.ArmLine[i].IsNearlyZero();
            const V Last=HasPrior ? Aim(Prior.ArmLine[i],Line).RotateVector(Prior.ArmPole[i]) : V::ZeroVector;
            const V OtherElbow=Global[Limbs[0].Lower].GetLocation()+State.Player;
            const V OtherWrist=Global[Limbs[0].Hand].GetLocation()+State.Player;
            Pole=Tennis::ConstrainElbow(P,Shoulder,Destination,Pole,Wrist.RotateVector(Fingers.GetSafeNormal()),
                Wrist.RotateVector(Curl),i,OtherElbow,OtherWrist,Last,Dt);
            if (HasPrior)
            {
                const double Angle=FMath::Atan2((Last^Pole)|Line,Last|Pole);
                const double Span=V::Dist(Destination,Shoulder);
                const double NearLimit=FMath::SmoothStep(42.,56.,Span-(Coupled ? 0. : 10.48));
                const double Limit=Dt*FMath::Lerp(19.,39.,NearLimit);
                Pole=Q(Line,FMath::Clamp(Angle,-Limit,Limit)).RotateVector(Last);
            }
            return Pole.GetSafeNormal();
        };
        V OpenGuide{};
        if (!i && !P.Solved[i])
        {
            // Include the open palm in the lower link so the wrist follows the solved forearm.
            const V FromShoulder=(P.Hands[i]-Shoulder).GetSafeNormal();
            const V OpenPole=Shoulder+Hinge(FromShoulder,P.Hands[i]);
            const auto [Joint,Tip]=BendPoint(Shoulder,P.Hands[i],OpenPole,V::Dist(Rest(Upper),Rest(L.Lower)),
                V::Dist(Rest(L.Lower),Rest(Hand))+Fingers.Size()*.85);
            OpenGuide=Joint;
            Q Open=FRotationMatrix::MakeFromXZ(Tip-Joint,P.FreePalm).ToQuat()*
                FRotationMatrix::MakeFromXZ(Fingers,Curl).ToQuat().Inverse();
            if (ContinuePose && Grip<.999)
            {
                const Q Previous=Prior.LastWrist[i];
                const Q Level=Aim(Previous.RotateVector(Fingers),Tip-Joint)*Previous;
                Open=Q::Slerp(Level,Open,FMath::Min(1.,9*Dt/FMath::Max(.001,Level.AngularDistance(Open))));
            }
            Wrist=Q::Slerp(Open,Closed,Grip);
        }
        Prior.LastWrist[i]=Wrist;
        const V Palm=Wrist.RotateVector(Fingers*.85+Curl*(Grip*2.7+Fit*.1))-P.Axis*(Fit*.65);
        const V Extension=P.Hands[i]-Palm-Shoulder;
        const double ArmLength=V::Dist(Rest(Upper),Rest(L.Lower))+V::Dist(Rest(L.Lower),Rest(Hand));
        // Let the shoulder come forward as the top hand drives through a backhand.
        if (!P.Solved[i])
        {
            const double Reserve=Extension.Size()-(ArmLength-3.8);
            const double Slide=Reserve>0 ? Reserve*Reserve/(Reserve+3.3) : 0.;
            Shoulder+=Extension.GetSafeNormal()*Grip*FMath::Min(Slide,5.);
        }
        Place(Clavicle,Collar,Aim(Rest(Upper)-Rest(Clavicle),Shoulder-Collar));
        const V Line=(P.Hands[i]-Palm-Shoulder).GetSafeNormal();
        const V Pole=P.Solved[i] ? V::VectorPlaneProject(P.Elbows[i]-Shoulder,Line).GetSafeNormal() :
            Grip<.001 ? V::VectorPlaneProject(OpenGuide-Shoulder,Line).GetSafeNormal() : Hinge(Line,P.Hands[i]-Palm);
        Prior.ArmLine[i]=Line;
        Prior.ArmPole[i]=Pole;
        const V Guide=Shoulder+Pole;
        const V End=Limb(Upper,L.Lower,Hand,Shoulder,P.Hands[i]-Palm,Guide,Wrist,i);
        const double Flex=i ? Grip : FMath::Lerp(Grip,.22,1-Grip);
        if (Flex>0)
        {
            constexpr double Angles[]={58,134,185};
            constexpr double Wrapped[][3]={{13,102,156},{53,127,180},{65,133,181},{78,143,180}};
            for (int f=0;f<4;++f)
            {
                const auto& Finger=L.Fingers[f];
                int Parent=Hand;
                for (int j=0;j<3;++j)
                {
                    const int Joint=Finger[j];
                    const V Position=Global[Parent].TransformPosition(Skeleton.GetRefBonePose()[Joint].GetLocation());
                    const double CurlAngle=FMath::Lerp(Angles[j],Wrapped[f][j],Fit);
                    const Q Bend(Across.GetSafeNormal(),FMath::DegreesToRadians(Flex*CurlAngle*(i ? -1. : 1.)));
                    Place(Joint,State.Player+Position,Wrist*Bend);
                    Parent=Joint;
                }
            }
            const int Thumb=L.Thumb;
            const V Base=End+Wrist.RotateVector(Rest(Thumb)-Rest(Hand));
            const V Tip=Rest(L.ThumbTip)-Rest(Thumb);
            Place(Thumb,Base,Q::Slerp(Q::Identity,Aim(Wrist.RotateVector(Tip),P.Hands[i]+P.Axis*2-Base),Grip)*Wrist);
        }
        V Knuckles[5][3], Ends[5]{};
        const int Thumb[]={L.Thumb,L.ThumbMiddle,L.ThumbTip};
        for (int d=0;d<5;++d)
        {
            const int* Finger=d==4 ? Thumb : L.Fingers[d];
            for (int j=0;j<3;++j)
            {
                const int Index=Finger[j];
                if (!Driven[Index]) Global[Index]=Skeleton.GetRefBonePose()[Index]*Global[Skeleton.GetParentIndex(Index)];
                Knuckles[d][j]=Global[Index].GetLocation()+State.Player;
            }
            const Q Rotation=Global[Finger[2]].GetRotation()*BindPose[Finger[2]].GetRotation().Inverse();
            Ends[d]=Knuckles[d][2]+Rotation.RotateVector((Rest(Finger[2])-Rest(Finger[1]))*.82);
        }
        Tennis::Grasp(Knuckles,Ends,End,P.Hands[i],P.Axis,Grip,i,P.Hands[1],P.Face);
        for (int d=0;d<5;++d)
        {
            const int* Finger=d==4 ? Thumb : L.Fingers[d];
            for (int j=0;j<3;++j)
            {
                const V Bind=j==2 ? Rest(Finger[2])-Rest(Finger[1]) : Rest(Finger[j+1])-Rest(Finger[j]);
                const V Direction=(j==2 ? Ends[d] : Knuckles[d][j+1])-Knuckles[d][j];
                Place(Finger[j],Knuckles[d][j],Aim(Wrist.RotateVector(Bind),Direction)*Wrist);
            }
        }
        if (bDemo && bFixedFrames)
        {
            FString Sample;
            for (V Point : {Shoulder,Global[L.Lower].GetLocation()+State.Player,End,End+Palm,P.Racket,P.Axis,P.Face})
                Sample+=FString::Printf(TEXT(" %.5f %.5f %.5f"),Point.X,Point.Y,Point.Z);
            UE_LOG(LogTemp,Display,TEXT("DriveArm %d %d %d %.4f %.4f%s %.6f %.6f %.6f %.6f"),
                Evaluations[int(Far)]+1,int(Far),i,Grip,V::Dist(End+Palm,P.Hands[i]),*Sample,Wrist.X,Wrist.Y,Wrist.Z,Wrist.W);
        }
    }
    Prior.PoseTime=State.Time;
    Prior.Valid=true;
    // Uncontrolled bones inherit the animated parent, not its bind transform.
    TArray<FTransform> Local;
    Local.SetNumUninitialized(Global.Num());
    Local[0]=Global[0];
    for (int i=1;i<Global.Num();++i)
    {
        const int Parent=Skeleton.GetParentIndex(i);
        Local[i]=Driven[i] ? Global[i].GetRelativeTransform(Global[Parent]) : Skeleton.GetRefBonePose()[i];
        if (!Driven[i]) Global[i]=Local[i]*Global[Parent];
    }
    DressPlayer(P,Far,Global,Center,Chest);
    if (bDemo)
    {
        auto& Expected=ExpectedPose[int(Far)];
        if (Expected.Num()) UE_LOG(LogTemp,Error,TEXT("Animation missed evaluation far=%d"),int(Far));
        Expected.Reset();
        Expected.Append(Global);
    }
    CastChecked<UAthleteAnimInstance>(Mesh->GetAnimInstance())->SubmitPose(MoveTemp(Local));
}

void ABaselineGameMode::DressPlayer(const Tennis::Pose& P,bool Far,TConstArrayView<FTransform> Bones,V Hip,Q Upper)
{
    auto& Mesh=Far ? *FarMesh : *AthleteMesh;
    auto& State=Far ? Match.Opponent : Game;
    const V Origin=State.Player;
    auto Joint=[&](int Index) { return Bones[Index].GetLocation()+Origin; };
    auto Rotation=[&](int Index) { return Bones[Index].GetRotation()*BindPose[Index].GetRotation().Inverse(); };
    Tennis::HumanPose Body;
    Body.Hip=Hip;
    Body.Pelvis=Turn(P.Hips);
    Body.Chest=Hip+(P.Chest-P.Hip);
    Body.Torso=Upper;
    Body.Head=Hip+(P.Head-P.Hip);
    Body.Look=FRotator(P.LookPitch,P.Look,0).Quaternion();
    for (int i=0;i<2;++i)
    {
        const auto& L=Limbs[i];
        Body.Thigh[i]=Joint(L.Thigh);
        Body.Knee[i]=Joint(L.Calf);
        Body.Ankle[i]=Joint(L.Foot);
        Body.Foot[i]=Rotation(L.Foot);
        Body.Shoulder[i]=Joint(L.Upper);
        Body.Elbow[i]=Joint(L.Lower);
        Body.Wrist[i]=Joint(L.Hand);
        const int Thumb[]={L.Thumb,L.ThumbMiddle,L.ThumbTip};
        for (int d=0;d<5;++d)
        {
            const int* Finger=d==4 ? Thumb : L.Fingers[d];
            for (int j=0;j<3;++j) Body.Knuckle[i][d][j]=Joint(Finger[j]);
            const V Tip=BindPose[Finger[2]].GetLocation()-BindPose[Finger[1]].GetLocation();
            Body.Tip[i][d]=Joint(Finger[2])+Rotation(Finger[2]).RotateVector(Tip*.82);
        }
    }

    static thread_local Tennis::Surface Surfaces[2];
    auto& M=Surfaces[int(Far)];
    M.BeginFrame(!Mesh.GetNumSections(),!Far && PoseStream.IsValid());
    Tennis::DrawSkin(M,Body,Far);
    Tennis::DrawRacket(M,P);
    if (M.Record) M.WriteFrame(*PoseStream,Hip,State.B.P);
    Mesh.SetWorldLocationAndRotation(V::ZeroVector,Far ? Turn(180) : Q::Identity);
    M.Apply(Mesh);
}
