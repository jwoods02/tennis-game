#include "BakeMovementCommandlet.h"

#if WITH_EDITOR
#include "ContinuousCapture.h"
#include "PlayerKinematics.h"
#include "RecordedRally.h"
#include "PoseSearch/PoseSearchDatabase.h"
#include "PoseSearch/PoseSearchSchema.h"
#include "PoseSearch/PoseSearchFeatureChannel_Position.h"
#include "PlayerSkin.h"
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
constexpr double UpperLeg=42.572, LowerLeg=40.197, HipHeight=97.6847;

struct Joint
{
    FName Name;
    int Parent, Source;
    FVector Rest;
};

struct Rig
{
    TArray<Joint> Joints;
    int Map[BoneCount]{};

    explicit Rig(bool WithRacket=false)
    {
        Joints.Add({TEXT("root"),-1,-1,FVector::ZeroVector});
        auto Add=[&](FString Name,int Parent,int Source,V Rest)
        {
            Map[Source]=Joints.Add({FName(*Name),Parent,Source,Rest});
            return Map[Source];
        };
        int Hip=Add(TEXT("pelvis"),0,Pelvis,{});
        int Back=Add(TEXT("waist"),Hip,Waist,V(0,0,16.8));
        int Torso=Add(TEXT("chest"),Back,Chest,V(0,0,48));
        int Throat=Add(TEXT("neck"),Torso,Neck,V(0,0,58));
        Add(TEXT("head"),Throat,Head,V(0,0,70));
        for (int I=0;I<2;++I)
        {
            const int Base=SpineCount+I*LimbCount;
            const double Side=I ? 1. : -1.;
            auto LimbJoint=[&](const TCHAR* Name,int Parent,int Source,V Rest)
            {
                return Add(FString(Name)+(I ? TEXT("_r") : TEXT("_l")),Parent,Base+Source,Rest);
            };
            const V Shoulder(0,Side*20,48), Bend(0,Side*50.34,48);
            int Clavicle=LimbJoint(TEXT("collar"),Torso,Collar,Shoulder);
            LimbJoint(TEXT("yoke"),Clavicle,Yoke,Shoulder);
            int Upper=LimbJoint(TEXT("upperarm"),Clavicle,Biceps,Shoulder);
            LimbJoint(TEXT("elbow"),Upper,Elbow,Bend);
            int Lower=LimbJoint(TEXT("lowerarm"),Upper,Forearm,Bend);
            int Palm=LimbJoint(TEXT("hand"),Lower,Hand,V(0,Side*77.315,48));
            if (WithRacket)
            {
                for (int D=0;D<5;++D)
                {
                    const auto& K=Knuckles[D];
                    V Rest(K[0],Side*(77.315+K[1]),48+K[2]);
                    int Parent=Palm;
                    for (int J=0;J<3;++J)
                    {
                        Parent=LimbJoint(*FString::Printf(TEXT("finger_%d_%d"),D,J),Parent,Fingers+D*3+J,Rest);
                        if (J<2) Rest.Y+=Side*Length[D][J];
                    }
                }
                if (I) Joints.Add({TEXT("racket"),Palm,-1,V(0,85.815,48)});
            }
            else
                for (int J=Fingers;J<LimbCount;++J) Map[Base+J]=Palm;

            const V Top(.53,Side*9.01,-1.45), Mid=Top-V::UpVector*UpperLeg;
            LimbJoint(TEXT("socket"),Hip,Socket,Top);
            LimbJoint(TEXT("fold"),Hip,Fold,Top);
            int Leg=LimbJoint(TEXT("thigh"),Hip,Thigh,Top);
            LimbJoint(TEXT("knee"),Leg,Knee,Mid);
            int Shin=LimbJoint(TEXT("calf"),Leg,Calf,Mid);
            Map[Base+Toe]=LimbJoint(TEXT("foot"),Shin,Shoe,Mid-V::UpVector*LowerLeg);
        }
    }

    void Bind(FReferenceSkeleton& Ref) const
    {
        FReferenceSkeletonModifier Edit(Ref,nullptr);
        for (const auto& J : Joints)
        {
            V Local=J.Rest;
            if (J.Parent==0) Local.Z+=HipHeight;
            if (J.Parent>0) Local-=Joints[J.Parent].Rest;
            Edit.Add(FMeshBoneInfo(J.Name,J.Name.ToString(),J.Parent),FTransform(Local));
        }
    }
};

bool BuildMesh(USkeletalMesh& Mesh,USkeleton& Skeleton,const Rig& Rigging,UMaterial* Kit)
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
            Colors[Corners[J]]=FVector4f(Skin.Kit[0][K].ReinterpretAsLinear());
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
    TArray<FTransform> Global;
    Global.SetNum(Tracks.Num());
    for (const HumanPose& P : Samples)
    {
        Bone Bones[BoneCount];
        PoseBones(P,Bones);
        Global[0]=FTransform(V(P.Hip.X+1250,P.Hip.Y,0));
        Tracks[0].Append(Global[0]);
        for (int I=1;I<Tracks.Num();++I)
        {
            const auto& J=Rigging.Joints[I];
            if (J.Source<0)
            {
                const FTransform& Handle=Handles[Tracks[I].Positions.Num()];
                Global[I]=FTransform(Handle.GetRotation(),Handle.GetLocation()+V(1250,0,0));
                Tracks[I].Append(Global[I].GetRelativeTransform(Global[J.Parent]));
                continue;
            }
            const auto& B=Bones[J.Source];
            const Q Rotation=FRotationMatrix::MakeFromXY(B.X,B.Y).ToQuat();
            Global[I]=FTransform(Rotation,B.Origin+Rotation.RotateVector(J.Rest)+V(1250,0,0));
            Tracks[I].Append(Global[I].GetRelativeTransform(Global[J.Parent]));
        }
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

bool BakeSteps()
{
    constexpr int Hz=50, Stride=Rate/Hz;
    auto* Kit=LoadObject<UMaterial>(nullptr,TEXT("/Game/MovementStudy/M_CourtKit.M_CourtKit"));
    RecordedRally::Library Library;
    if (!Kit || !Library.LoadPack(false)) return false;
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
    RecordedRally Idle(Library);
    Practice Waiting;
    int IdleTicks=0;
    for (int I=0;I<Hz*4/5;++I)
    {
        const int Target=1+FMath::RoundToInt(I/(Hz*Step));
        while (IdleTicks<Target)
        {
            Idle.Advance(Waiting,0);
            ++IdleTicks;
        }
        Append(Idle.CurrentBody(),Idle.Grip);
    }
    Samples.Add(HumanPose(Samples[0]));
    Handles.Add(FTransform(Handles[0]));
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
        const int End=Samples.Num();
        TArray<HumanPose> Run(Samples.GetData()+First,End-First);
        RetargetLegs(Run,true,Stride);
        for (int J=First;J<End;++J)
        {
            Handles[J].AddToTranslation(Run[J-First].Hip-Samples[J].Hip);
            Samples[J]=Run[J-First];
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
