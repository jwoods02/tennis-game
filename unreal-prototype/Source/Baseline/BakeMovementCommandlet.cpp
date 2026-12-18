#include "BakeMovementCommandlet.h"

#if WITH_EDITOR
#include "ContinuousCapture.h"
#include "BakeTennisGraph.h"
#include "PlayerKinematics.h"
#include "RecordedRally.h"
#include "PoseSearch/PoseSearchDatabase.h"
#include "PoseSearch/PoseSearchSchema.h"
#include "PoseSearch/PoseSearchFeatureChannel_Position.h"
#include "CourtRig.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/Skeleton.h"
#include "AssetCompilingManager.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/Material.h"
#include "MeshDescription.h"
#include "SkeletalMeshAttributes.h"
#include "StaticToSkeletalMeshConverter.h"
#include "UObject/SavePackage.h"

namespace
{
using namespace Tennis;
using namespace Tennis::PlayerSkin;
constexpr int Rate=200;

bool BuildMesh(USkeletalMesh& Mesh,USkeleton& Skeleton,const Rig& Rigging,UMaterial* Kit,bool Far=false)
{
    Asset Skin;
    if (!Skin.Load()) return false;
    FReferenceSkeleton Ref;
    Rigging.Bind(Ref);
    FMeshDescription Data;
    FSkeletalMeshAttributes Attr(Data);
    Attr.Register();
    auto Positions=Data.GetVertexPositions();
    auto Weights=Attr.GetVertexSkinWeights();
    auto Colors=Attr.GetVertexInstanceColors();
    auto UV=Attr.GetVertexInstanceUVs();
    UV.SetNumChannels(1);
    const auto Group=Data.CreatePolygonGroup();
    Attr.GetPolygonGroupMaterialSlotNames()[Group]=TEXT("Kit");
    for (const auto& P : Skin.Bind)
    {
        const auto ID=Data.CreateVertex();
        Positions[ID]=FVector3f(P.X,P.Y,P.Z+HipHeight);
        const auto& W=Skin.Groups[int(P.W)];
        const int A=Rigging.Map[W.A], B=Rigging.Map[W.B];
        using UE::AnimationCore::FBoneWeight;
        const FBoneWeight Pair[]={FBoneWeight(A,uint16(65535-W.Blend)),FBoneWeight(B,W.Blend)};
        const FBoneWeight Single[]={FBoneWeight(A,1.f)};
        if (A==B) Weights.Set(ID,Single);
        else Weights.Set(ID,Pair);
    }
    for (int I=0;I<Skin.Indices.Num();I+=3)
    {
        FVertexInstanceID Corners[3];
        for (int J=0;J<3;++J)
        {
            const int K=Skin.Indices[I+J];
            Corners[J]=Data.CreateVertexInstance(FVertexID(K));
            Colors[Corners[J]]=FVector4f(Skin.Kit[int(Far)][K].ReinterpretAsLinear());
            UV.Set(Corners[J],0,FVector2f(J==1,J==2));
        }
        Data.CreateTriangle(Group,Corners);
    }
    FSkeletalMaterial Materials[]={FSkeletalMaterial(Kit,TEXT("Kit"),TEXT("Kit"))};
    FStaticToSkeletalMeshConverter::FInitializationParams Options;
    Options.Materials=Materials;
    Options.bRecomputeNormals=true;
    const FMeshDescription* LODs[]={&Data};
    Mesh.SetHasVertexColors(true);
    Mesh.SetVertexColorGuid(FGuid::NewGuid());
    Mesh.SetSkeleton(&Skeleton);
    if (!FStaticToSkeletalMeshConverter::InitializeSkeletalMeshFromMeshDescriptions(&Mesh,LODs,Ref,Options)) return false;
    return Skeleton.MergeAllBonesToBoneTree(&Mesh);
}

void RetargetLegs(TArray<HumanPose>& Frames,bool Ground,int Stride=1)
{
    TArray<double> Drops;
    Drops.Init(0.,Frames.Num());
    for (int Side=0;Side<2;++Side)
    {
        TArray<V> Toes;
        for (const auto& P : Frames)
            Toes.Add(P.Ankle[Side]+P.Foot[Side].RotateVector(V(15,0,-13.4657)));
        for (int I=0;I<Frames.Num();++I)
        {
            auto& P=Frames[I];
            const V Top=P.Hip+P.Pelvis.RotateVector(V(.53,Side ? 9.01 : -9.01,-1.45));
            if (!Ground)
            {
                const V Upper=(P.Knee[Side]-P.Thigh[Side]).GetSafeNormal();
                const V Lower=(P.Ankle[Side]-P.Knee[Side]).GetSafeNormal();
                P.Thigh[Side]=Top;
                P.Knee[Side]=Top+Upper*UpperLeg;
                P.Ankle[Side]=P.Knee[Side]+Lower*LowerLeg;
                continue;
            }
            P.Thigh[Side]=Top;
            auto& Ankle=P.Ankle[Side];
            const double Heel=Ankle.Z+P.Foot[Side].RotateVector(V(-6,0,-13.4657)).Z;
            const double Height=FMath::Min(Heel,Toes[I].Z);
            Ankle.Z-=Height*(1.-FMath::SmoothStep(.5,3.,Height));

            // Stabilise a slow forefoot locally so the heel remains free to pivot.
            V Offset=V::ZeroVector;
            double Weight=0;
            for (int J=FMath::Max(0,I-24/Stride);J<=FMath::Min(I+24/Stride,Frames.Num()-1);++J)
            {
                V Delta=Toes[J]-Toes[I];
                Delta.Z=0;
                const double W=(1.-FMath::SmoothStep(1.,5.,Delta.Size()))*(1.-FMath::SmoothStep(1.,4.,Toes[J].Z));
                Offset+=W*Delta;
                Weight+=W;
            }
            Ankle+=Offset/FMath::Max(1.,Weight)*FMath::SmoothStep(12.,36.,Weight*Stride)*(1.-FMath::SmoothStep(1.,4.,Toes[I].Z));
            const double Reach=UpperLeg+LowerLeg-.5;
            const double MaxHeight=FMath::Sqrt(FMath::Max(0.,Reach*Reach-FVector::DistSquared2D(Ankle,Top)));
            Drops[I]=FMath::Max(Drops[I],FMath::Min(5.,Top.Z-Ankle.Z-MaxHeight));
        }
    }
    if (!Ground) return;
    for (int I=0;I<Frames.Num();++I)
    {
        auto& P=Frames[I];
        double Drop=0;
        for (int J=FMath::Max(0,I-18/Stride);J<=FMath::Min(I+18/Stride,Frames.Num()-1);++J)
            Drop=FMath::Max(Drop,Drops[J]*(1.-FMath::SmoothStep(0.,18.,double(FMath::Abs(J-I)*Stride))));
        P.Hip.Z-=Drop;
        P.Chest.Z-=Drop;
        P.Head.Z-=Drop;
        for (int Side=0;Side<2;++Side)
        {
            P.Shoulder[Side].Z-=Drop;
            P.Elbow[Side].Z-=Drop;
            P.Wrist[Side].Z-=Drop;
            P.Thigh[Side].Z-=Drop;
            const auto Leg=BendPoint(P.Thigh[Side],P.Ankle[Side],P.Knee[Side],UpperLeg,LowerLeg);
            P.Knee[Side]=Leg.Key;
            P.Ankle[Side]=Leg.Value;
        }
    }
}

struct Track
{
    TArray<FVector3f> Positions,Scales;
    TArray<FQuat4f> Rotations;

    void Append(const FTransform& Local)
    {
        Positions.Add(FVector3f(Local.GetLocation()));
        auto Rotation=FQuat4f(Local.GetRotation());
        if (!Rotations.IsEmpty()) Rotation.EnforceShortestArcWith(Rotations.Last());
        Rotations.Add(Rotation);
        Scales.Add(FVector3f::OneVector);
    }
};

bool BakeClip(UAnimSequence& Sequence,USkeleton& Skeleton,const Rig& Rigging,const TArray<HumanPose>& Samples,
    const TArray<FTransform>& Handles={},int Hz=Rate)
{
    TArray<Track> Tracks;
    Tracks.SetNum(Rigging.Joints.Num());
    TArray<FTransform> Local;
    for (int I=0;I<Samples.Num();++I)
    {
        Rigging.LocalPose(Samples[I],Handles.IsEmpty() ? FTransform::Identity : Handles[I],Local);
        Local[0].AddToTranslation(V(1250,0,0));
        for (int J=0;J<Tracks.Num();++J) Tracks[J].Append(Local[J]);
    }
    Sequence.SetSkeleton(&Skeleton);
    auto& Controller=Sequence.GetController();
    Controller.OpenBracket(FText::FromString(TEXT("Court capture")),false);
    Controller.InitializeModel();
    Controller.SetFrameRate(FFrameRate(Hz,1),false);
    Controller.SetNumberOfFrames(FFrameNumber(Samples.Num()-1),false);
    bool Valid=true;
    for (int I=0;I<Tracks.Num();++I)
    {
        const FName Name=Rigging.Joints[I].Name;
        const auto& T=Tracks[I];
        Valid&=Controller.AddBoneCurve(Name,false) &&
            Controller.SetBoneTrackKeys(Name,T.Positions,T.Rotations,T.Scales,false);
    }
    Controller.NotifyPopulated();
    Controller.CloseBracket(false);
    return Valid;
}

template<class T>
T* StudyAsset(const TCHAR* Name)
{
    auto* Package=CreatePackage(*(FString(TEXT("/Game/MovementStudy/"))+Name));
    return NewObject<T>(Package,Name,RF_Public|RF_Standalone);
}

bool Save(UObject* Object)
{
    UPackage* Package=Object->GetPackage();
    Package->MarkAsFullyLoaded();
    FString File=FPackageName::LongPackageNameToFilename(Package->GetName(),FPackageName::GetAssetPackageExtension());
    FSavePackageArgs Args;
    Args.TopLevelFlags=RF_Public|RF_Standalone;
    return UPackage::SavePackage(Package,Object,*File,Args);
}

bool BakeAthlete()
{
    AthleteBank Bank;
    if (!Bank.Load()) return false;
    auto* Original=LoadObject<UMaterial>(nullptr,TEXT("/Game/Player/M_Player.M_Player"));
    if (!Original) return false;
    const Rig Rigging(true);
    auto* Kit=DuplicateObject<UMaterial>(Original,CreatePackage(TEXT("/Game/MovementStudy/M_AthleteKit")),TEXT("M_AthleteKit"));
    Kit->SetFlags(RF_Public|RF_Standalone);
    Kit->SetUsageByFlag(MATUSAGE_SkeletalMesh,true);
    Kit->PostEditChange();
    auto* Skeleton=StudyAsset<USkeleton>(TEXT("AthleteSkeleton"));
    auto* Mesh=StudyAsset<USkeletalMesh>(TEXT("AthletePlayer"));
    auto* Rival=StudyAsset<USkeletalMesh>(TEXT("AthleteOpponent"));
    if (!BuildMesh(*Mesh,*Skeleton,Rigging,Kit) || !BuildMesh(*Rival,*Skeleton,Rigging,Kit,true)) return false;
    Skeleton->SetPreviewMesh(Mesh);
    auto* Steps=StudyAsset<UAnimSequence>(TEXT("AthleteSteps"));
    auto* Ready=StudyAsset<UAnimSequence>(TEXT("AthleteReady"));
    Ready->bLoop=true;
    Steps->bEnableRootMotion=true;
    Steps->bForceRootLock=true;

    constexpr int Hz=50;
    TArray<HumanPose> Samples;
    TArray<FTransform> Handles;
    TArray<FAthletePassage> Ranges;
    auto Append=[&](V* Markers,double Speed)
    {
        auto Body=PoseFromJoints(Markers,-9.f);
        Pose Grip;
        CarryRacket(Body,Grip,Speed);
        HoldRecordedRacket(Body,Grip);
        Samples.Add(Body);
        Handles.Emplace(FRotationMatrix::MakeFromXY(Grip.Axis,Grip.Face).ToQuat(),Grip.Hand);
    };
    const AthleteFrame* Set=nullptr;
    double Best=BIG_NUMBER;
    for (int Index : Bank.Splits)
    {
        const auto& C=Bank.Clips[Index];
        for (int I=C.Center+10;I<C.Center+25;++I)
        {
            const auto& F=C.Frames[I];
            const V Feet=F.Joint(14)-F.Joint(13);
            const double Cost=F.Velocity().Size2D()+2.*FMath::Abs(Feet.Y-71.)+FMath::Abs(Feet.X)+
                FMath::Abs(F.Joint(3).X-F.Joint(4).X);
            if (Cost>=Best || Feet.Y<54 || F.Support()!=3) continue;
            Set=&F;
            Best=Cost;
        }
    }
    if (!Set) return false;
    for (int I=0;I<=96;++I)
    {
        const double Phase=I*2.*PI/96.;
        const double Sway=FMath::Sin(Phase)*4.7+1.2*FMath::Sin(3.*Phase);
        const V Offset(-1250+1.5*FMath::Sin(2.*Phase),Sway,-3.-1.9*FMath::Cos(4.*Phase));
        V P[21];
        for (int J=0;J<21;++J) P[J]=Offset+Set->Joint(J);
        for (int Side : {0,1})
        {
            const double Sign=Side ? 1. : -1.;
            P[13+Side]=V(-1250.-Sign*5.,Sign*35.,13.47);
            const V Sole=FRotator(-9.-1.8*FMath::Max(0.,-Sway*Sign),Sign*17.,0).Vector();
            P[15+Side]=P[13+Side]+Sole*16.;
            P[17+Side]=P[13+Side]-Sole*5.;
            P[11+Side]=BendPoint(P[9+Side],P[13+Side],P[11+Side],UpperLeg,LowerLeg).Key;
        }
        Append(P,0.);
    }
    if (!BakeClip(*Ready,*Skeleton,Rigging,Samples,Handles,Hz)) return false;
    Samples.Reset();
    Handles.Reset();

    auto Include=[&](int Index,bool Sprint,double Yaw,double Stride)
    {
        const auto& C=Bank.Clips[Index];
        const FQuat Turn(V::UpVector,FMath::DegreesToRadians(Yaw));
        const int Start=Samples.Num();
        for (int I=0;I<C.Count;I+=2)
        {
            const auto& F=C.Frames[I];
            const double T=double(I-C.Center)/C.Hz;
            const V Root=V(-1250,0,0)+Turn.RotateVector(C.Position(T)-C.Position(-.72))*Stride;
            const V Across=Turn.RotateVector(F.Joint(4)-F.Joint(3));
            const double Rotation=FMath::Atan2(-Across.X,Across.Y);
            const double Clamp=FMath::DegreesToRadians(Sprint ? 87. : 64.);
            const FQuat Upper=FQuat(V::UpVector,FMath::Clamp(Rotation,-Clamp,Clamp)-Rotation)*Turn;
            V P[21];
            for (int J=0;J<21;++J)
            {
                auto Offset=F.Joint(J);
                if (J>=11 && J<19)
                {
                    const double Reach=FMath::Lerp(1.,Stride,J<13 ? .42 : .78);
                    Offset.X*=Reach;
                    Offset.Y*=Reach;
                }
                P[J]=Root+(J<9 || J>=19 ? Upper : Turn).RotateVector(Offset);
            }
            Append(P,F.Velocity().Size2D()*Stride);
        }
        const FFloatInterval Range(float(Start+7)/Hz,float(Samples.Num()-21)/Hz);
        Ranges.Add({Range,Sprint});
    };
    int Counts[3]{};
    for (int I : Bank.Strides)
    {
        const auto& C=Bank.Clips[I];
        const auto Travel=C.Position(.38)-C.Position(-.38);
        const int Group=Travel.X>FMath::Abs(Travel.Y) ? 1 : Travel.Y>0 ? 2 : 0;
        if (++Counts[Group]>42) continue;
        Include(I,true,0.,1.);
        if (Counts[Group]%4==0) Include(I,true,Group==2 ? -29. : 29.,1.09);
    }
    for (int I : Bank.Gathers)
    {
        const auto& C=Bank.Clips[I];
        Include(I,false,0.,1.);
        const double Side=FMath::Sign(C.Velocity(0.).Y);
        const double Arc=FMath::RadiansToDegrees(FMath::Atan2(C.Velocity(0.).Y,C.Velocity(0.).X));
        if (I%3==0) Include(I,false,Side*163.-Arc,1.17);
        if (I%4==1) Include(I,false,-Side*41.,.76);
        if (I%5==2) Include(I,true,Side*148.-Arc,1.26);
    }
    for (int I : Bank.Splits) Include(I,false,0.,.89);
    for (int Side : {0,1})
        for (int I : Bank.Turns[Side]) Include(I,true,0.,1.);
    UE_LOG(LogTemp,Display,TEXT("Athlete footwork: %d intervals, %d poses"),Ranges.Num(),Samples.Num());
    if (!BakeClip(*Steps,*Skeleton,Rigging,Samples,Handles,Hz)) return false;
    FAssetCompilingManager::Get().FinishAllCompilation();
    if (!Save(Kit) || !Save(Skeleton) || !Save(Mesh) || !Save(Rival) || !Save(Steps) || !Save(Ready)) return false;
    return BakeAthleteGraph(*Skeleton,*Steps,*Ready,Ranges,Save);
}

bool BakeMatch()
{
    auto* Kit=LoadObject<UMaterial>(nullptr,TEXT("/Game/MovementStudy/M_CourtKit.M_CourtKit"));
    auto* Skeleton=LoadObject<USkeleton>(nullptr,TEXT("/Game/MovementStudy/MovementSkeleton.MovementSkeleton"));
    auto* Steps=LoadObject<UAnimSequence>(nullptr,TEXT("/Game/MovementStudy/CourtSteps.CourtSteps"));
    RecordedRally::Library Library;
    if (!Kit || !Skeleton || !Steps || !Library.Load() || !Library.LoadRuns()) return false;
    const Rig Rigging(true);
    auto* Rival=StudyAsset<USkeletalMesh>(TEXT("MatchOpponent"));
    if (!BuildMesh(*Rival,*Skeleton,Rigging,Kit,true)) return false;
    auto* Actions=StudyAsset<UAnimSequence>(TEXT("TennisActions"));
    auto* Ready=StudyAsset<UAnimSequence>(TEXT("ReadyLoop"));
    Ready->bLoop=true;
    TArray<HumanPose> Samples;
    TArray<FTransform> Handles;
    auto Append=[&](const HumanPose& Body,const Pose& Grip)
    {
        Samples.Add(Body);
        Handles.Emplace(FRotationMatrix::MakeFromXY(Grip.Axis,Grip.Face).ToQuat(),Grip.Hand);
    };
    RecordedRally Idle(Library);
    Practice Waiting;
    for (int I=0;I<192;++I)
    {
        Idle.Advance(Waiting,0);
        if (I%4==0) Append(Idle.CurrentBody(),Idle.Grip);
    }
    Samples.Add(HumanPose(Samples[0]));
    Handles.Add(FTransform(Handles[0]));
    if (!BakeClip(*Ready,*Skeleton,Rigging,Samples,Handles,60)) return false;
    Samples.Reset();
    Handles.Reset();
    for (int I=0;I<Library.Frames.Num();I+=RecordedRally::Library::Stride)
    {
        const auto& Frame=Library.Frames[I];
        V Markers[21];
        for (int J=0;J<21;++J) Markers[J]=Frame.Joint(J)+V(-1250,0,0);
        auto Body=PoseFromJoints(Markers,Library.ShoePitch);
        Pose Grip;
        Grip.Axis=Frame.Racket().GetAxisX();
        Grip.Face=Frame.Racket().GetAxisY();
        HoldRecordedRacket(Body,Grip);
        Append(Body,Grip);
    }
    Actions->bForceRootLock=true;
    if (!BakeClip(*Actions,*Skeleton,Rigging,Samples,Handles,RecordedRally::Library::IndexHz)) return false;
    FAssetCompilingManager::Get().FinishAllCompilation();
    if (!Save(Rival) || !Save(Ready) || !Save(Actions)) return false;
    return BakeTennisGraph(*Skeleton,*Steps,*Ready,*Actions,Library,Save);
}

bool BakeSteps()
{
    constexpr int Hz=RecordedRally::Library::IndexHz, Stride=Rate/Hz;
    auto* Kit=LoadObject<UMaterial>(nullptr,TEXT("/Game/MovementStudy/M_CourtKit.M_CourtKit"));
    RecordedRally::Library Library;
    if (!Kit || !Library.LoadPack(false) || !Library.LoadRuns()) return false;
    const Rig Rigging(true);
    auto* Skeleton=StudyAsset<USkeleton>(TEXT("MovementSkeleton"));
    auto* Mesh=StudyAsset<USkeletalMesh>(TEXT("MovementPlayer"));
    if (!BuildMesh(*Mesh,*Skeleton,Rigging,Kit)) return false;
    Skeleton->SetPreviewMesh(Mesh);
    auto* Sequence=StudyAsset<UAnimSequence>(TEXT("CourtSteps"));
    Sequence->bEnableRootMotion=true;
    Sequence->bForceRootLock=true;
    auto* Schema=StudyAsset<UPoseSearchSchema>(TEXT("StepSchema"));
    Schema->AddSkeleton(Skeleton);
    Schema->SampleRate=Hz;
    Schema->DataPreprocessor=EPoseSearchDataPreprocessor::None;
    auto Channel=[&](const TCHAR* Name,float Time)
    {
        auto* Position=NewObject<UPoseSearchFeatureChannel_Position>(Schema);
        Position->Bone.BoneName=Name;
        Position->OriginBone.BoneName=TEXT("root");
        Position->SampleTimeOffset=Time;
        Schema->AddChannel(Position);
    };
    Channel(TEXT("root"),.16f);
    Channel(TEXT("root"),.32f);
    Channel(TEXT("foot_l"),0);
    Channel(TEXT("foot_r"),0);
    Channel(TEXT("hand_r"),0);
    Schema->PostEditChange();
    auto* Database=StudyAsset<UPoseSearchDatabase>(TEXT("StepDatabase"));
    Database->Schema=Schema;
    Database->PoseSearchMode=EPoseSearchMode::BruteForce;

    TArray<HumanPose> Samples;
    TArray<FTransform> Handles;
    auto Append=[&](HumanPose Body,Pose Grip)
    {
        Samples.Add(Body);
        Handles.Emplace(FRotationMatrix::MakeFromXY(Grip.Axis,Grip.Face).ToQuat(),Grip.Hand);
    };
    for (const auto& Range : Library.Recoveries)
    {
        const int First=Samples.Num();
        V Root(-1250,0,0);
        for (int I=Range.Start;I<Range.End;I+=Stride)
        {
            const auto& Frame=Library.Frames[I];
            V Markers[21];
            for (int J=0;J<21;++J) Markers[J]=Root+Frame.Joint(J);
            auto Body=PoseFromJoints(Markers,Library.ShoePitch);
            Pose Grip;
            Grip.Axis=Frame.Racket().GetAxisX();
            Grip.Face=Frame.Racket().GetAxisY();
            HoldRecordedRacket(Body,Grip);
            Append(Body,Grip);
            Root+=Frame.Velocity()/Hz;
        }
        FPoseSearchDatabaseAnimationAsset Entry;
        Entry.AnimAsset=Sequence;
        Entry.SamplingRange=FFloatInterval((First+1.f)/Hz,(Samples.Num()-18.f)/Hz);
        Database->AddAnimationAsset(Entry);
    }
    if (!BakeClip(*Sequence,*Skeleton,Rigging,Samples,Handles,Hz)) return false;
    FAssetCompilingManager::Get().FinishAllCompilation();
    if (!Save(Skeleton) || !Save(Mesh) || !Save(Sequence) || !Save(Schema) || !Save(Database)) return false;
    UE_LOG(LogTemp,Display,TEXT("Court steps baked %d intervals, %d frames"),Library.Recoveries.Num(),Samples.Num());
    return true;
}
}
#endif

int32 UBakeMovementCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
    if (FParse::Param(FCommandLine::Get(),TEXT("CheckAthletes"))) return Tennis::CheckAthletes() ? 0 : 1;
    if (FParse::Param(FCommandLine::Get(),TEXT("AthleteGraph"))) return BakeAthlete() ? 0 : 1;
    if (FParse::Param(FCommandLine::Get(),TEXT("MatchGraph"))) return BakeMatch() ? 0 : 1;
    if (FParse::Param(FCommandLine::Get(),TEXT("Steps"))) return BakeSteps() ? 0 : 1;
    Tennis::ContinuousCapture Clip;
    if (!Clip.Load(FPaths::ProjectContentDir()/TEXT("Player/Continuous.opt"))) return 1;
    auto* Skeleton=StudyAsset<USkeleton>(TEXT("CourtSkeleton"));
    auto* Mesh=StudyAsset<USkeletalMesh>(TEXT("CourtAthlete"));
    auto* Raw=StudyAsset<UAnimSequence>(TEXT("Recorded"));
    auto* Adjusted=StudyAsset<UAnimSequence>(TEXT("Grounded"));
    const Rig Rigging;
    auto* Original=LoadObject<UMaterial>(nullptr,TEXT("/Game/Player/M_Player.M_Player"));
    if (!Original) return 1;
    auto* Kit=DuplicateObject<UMaterial>(Original,CreatePackage(TEXT("/Game/MovementStudy/M_CourtKit")),TEXT("M_CourtKit"));
    Kit->SetFlags(RF_Public|RF_Standalone);
    Kit->SetUsageByFlag(MATUSAGE_SkeletalMesh,true);
    Kit->PostEditChange();
    if (!BuildMesh(*Mesh,*Skeleton,Rigging,Kit)) return 1;
    Skeleton->SetPreviewMesh(Mesh);
    TArray<HumanPose> Frames;
    for (int I=0;I<Clip.SampleCount();++I) Frames.Add(Clip.BodyAt(double(I)/Rate));
    auto Uncorrected=Frames;
    RetargetLegs(Uncorrected,false);
    RetargetLegs(Frames,true);
    if (!BakeClip(*Raw,*Skeleton,Rigging,Uncorrected)) return 1;
    if (!BakeClip(*Adjusted,*Skeleton,Rigging,Frames)) return 1;
    FAssetCompilingManager::Get().FinishAllCompilation();
    if (!Save(Kit) || !Save(Skeleton) || !Save(Mesh) || !Save(Raw) || !Save(Adjusted)) return 1;
    UE_LOG(LogTemp,Display,TEXT("Movement study baked %d frames"),Frames.Num());
    return 0;
#else
    return 1;
#endif
}
