#include "BakeMovementCommandlet.h"

#if WITH_EDITOR
#include "ContinuousCapture.h"
#include "PlayerKinematics.h"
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

    Rig()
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

void RetargetLegs(TArray<HumanPose>& Frames,bool Ground)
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
            for (int J=FMath::Max(0,I-24);J<=FMath::Min(I+24,Frames.Num()-1);++J)
            {
                V Delta=Toes[J]-Toes[I];
                Delta.Z=0;
                const double W=(1.-FMath::SmoothStep(1.,5.,Delta.Size()))*(1.-FMath::SmoothStep(1.,4.,Toes[J].Z));
                Offset+=W*Delta;
                Weight+=W;
            }
            Ankle+=Offset/FMath::Max(1.,Weight)*FMath::SmoothStep(12.,36.,Weight)*(1.-FMath::SmoothStep(1.,4.,Toes[I].Z));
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
        for (int J=FMath::Max(0,I-18);J<=FMath::Min(I+18,Frames.Num()-1);++J)
            Drop=FMath::Max(Drop,Drops[J]*(1.-FMath::SmoothStep(0.,18.,double(FMath::Abs(J-I)))));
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

bool BakeClip(UAnimSequence& Sequence,USkeleton& Skeleton,const Rig& Rigging,const TArray<HumanPose>& Samples)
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
    Controller.SetFrameRate(FFrameRate(Rate,1),false);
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
}
#endif

int32 UBakeMovementCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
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
