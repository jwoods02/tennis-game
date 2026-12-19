#include "MovementLab.h"
#include "Athlete.h"
#include "AthleteSurface.h"
#include "Animation/AnimSequence.h"
#include "CourtRig.h"
#include "CourtAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "PoseSearch/PoseSearchDatabase.h"
#include "PoseSearch/PoseSearchDerivedData.h"
#include "PoseSearch/PoseSearchIndex.h"

namespace
{
const Tennis::PlayerSkin::Rig& CourtRig()
{
    static const Tennis::PlayerSkin::Rig Rig(true);
    return Rig;
}
}

bool FMovementLab::Start(AActor& Owner,UMaterialInterface* Kit,Tennis::RecordedRally::Library& Library)
{
    auto* Mesh=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/MovementStudy/MovementPlayer.MovementPlayer"));
    auto* Database=LoadObject<UPoseSearchDatabase>(nullptr,TEXT("/Game/MovementStudy/StepDatabase.StepDatabase"));
    auto* Sequence=LoadObject<UAnimSequence>(nullptr,TEXT("/Game/MovementStudy/CourtSteps.CourtSteps"));
    if (!Mesh || !Database || !Sequence || Mesh->GetSkeleton()!=Sequence->GetSkeleton()) return false;
#if WITH_EDITOR
    using namespace UE::PoseSearch;
    const auto Built=FAsyncPoseSearchDatabasesManagement::RequestAsyncBuildIndex(Database,
        ERequestAsyncBuildFlag::NewRequest | ERequestAsyncBuildFlag::WaitForCompletion);
    if (Built!=EAsyncBuildIndexResult::Success) return false;
#endif
    const auto& Index=Database->GetSearchIndex();
    if (!Index.GetNumPoses() || Index.GetPoseValues(0).Num()!=15) return false;
    if (!Library.LoadRuns()) return false;
    Player=NewObject<USkeletalMeshComponent>(&Owner);
    Player->SetSkeletalMesh(Mesh);
    Player->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Player->SetAnimInstanceClass(UCourtAnimInstance::StaticClass());
    Player->RegisterComponent();
    Player->SetComponentTickEnabled(false);
    if (!Player->GetAnimInstance() || !Player->DoesSocketExist(TEXT("racket"))) return false;
    Racket=NewObject<UProceduralMeshComponent>(&Owner);
    Racket->SetupAttachment(Player,TEXT("racket"));
    Racket->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Racket->SetMaterial(0,Kit);
    Racket->RegisterComponent();
    Tennis::Surface Surface;
    Tennis::Pose Grip;
    Grip.Axis=FVector::ForwardVector;
    Grip.Face=FVector::RightVector;
    Grip.Racket=Grip.Axis*Tennis::Racquet::PalmToCenter;
    Tennis::DrawRacket(Surface,Grip);
    Surface.Apply(*Racket);
    const auto& Joints=CourtRig().Joints;
    for (int I=0;I<Joints.Num();++I)
        if (Player->GetBoneIndex(Joints[I].Name)!=I) return false;

    Checking=FParse::Param(FCommandLine::Get(),TEXT("LabCheck"));
    using FClips=Tennis::RecordedRally::Library;
    TArray<FIntPoint> Sources;
    for (const auto& Range : Library.Recoveries)
        for (int I=Range.Start;I<Range.End;I+=FClips::Stride)
            Sources.Emplace(I,Range.End-1);

    for (int I=0;I<Index.GetNumPoses();++I)
    {
        const double Time=Database->GetRealAssetTime(I);
        const auto Values=Index.GetPoseValues(I);
        const int Sample=FMath::RoundToInt(Time*FClips::IndexHz);
        if (!Sources.IsValidIndex(Sample)) return false;
        const auto Source=Sources[Sample];
        if (Source.X+16*FClips::Stride>Source.Y) return false;
        auto Point=[&](int J){ return FVector(Values[J],Values[J+1],Values[J+2]); };
        Library.Candidates.Add({Source.X,Source.Y,Point(0),Point(3),Point(6),Point(9),Point(12),
            Source.X>=Library.SprintStart});
        if (Checking && I%11==0)
        {
            const auto Root=Sequence->ExtractRootTrackTransform(FAnimExtractContext(Time),nullptr);
            for (int J=0;J<2;++J)
            {
                const auto Later=Sequence->ExtractRootTrackTransform(FAnimExtractContext(Time+.16*(J+1)),nullptr);
                PathError=FMath::Max(PathError,FVector::Dist(Point(J*3),Later.GetRelativeTransform(Root).GetLocation()));
            }
        }
    }
    UE_LOG(LogTemp,Display,TEXT("Movement Lab ready with %d indexed poses"),Library.Candidates.Num());
    return true;
}

bool FMovementLab::Warmup(FVector& Stick) const
{
    if (!Checking || Frames>=270) return false;
    Stick=FVector(0,Frames<18 ? 0. : Frames<72 ? 1. : Frames<160 ? -1. : Frames<214 ? 1. : 0.,0);
    return true;
}

void FMovementLab::Draw(const Tennis::RecordedRally& Animation,const Tennis::Practice& Game)
{
    const auto& Body=Animation.CurrentBody();
    const auto& Grip=Animation.Grip;
    CourtRig().LocalPose(Body,FTransform(FRotationMatrix::MakeFromXY(Grip.Axis,Grip.Face).ToQuat(),Grip.Hand),Local);
    Player->SetWorldLocation(Local[0].GetLocation());
    Local[0]=FTransform::Identity;
    CastChecked<UCourtAnimInstance>(Player->GetAnimInstance())->Sample(Local);
    Player->TickAnimation(0,false);
    Player->RefreshBoneTransforms();
    if (!Checking) return;
    ++Frames;
    auto Measure=[&](FName Bone,const FVector& Target)
    {
        const FVector Actual=Player->GetSocketLocation(Bone);
        BodyError=Actual.ContainsNaN() || Target.ContainsNaN() ? BIG_NUMBER :
            FMath::Max(BodyError,FVector::Dist(Actual,Target));
    };
    Measure(TEXT("pelvis"),Body.Hip);
    Measure(TEXT("chest"),Body.Chest);
    Measure(TEXT("calf_l"),Body.Knee[0]);
    Measure(TEXT("calf_r"),Body.Knee[1]);
    Measure(TEXT("foot_l"),Body.Ankle[0]);
    Measure(TEXT("foot_r"),Body.Ankle[1]);
    Measure(TEXT("hand_l"),Body.Wrist[0]);
    Measure(TEXT("hand_r"),Body.Wrist[1]);
    Measure(TEXT("finger_1_1_r"),Body.Knuckle[1][1][1]);
    Measure(TEXT("racket"),Grip.Hand);
    const auto& Plant=Game.TurnPlant;
    if (Game.State==Tennis::Phase::Free && Plant.Time>=-.085 && Plant.Time<=.08)
    {
        const auto Outside=Player->GetSocketTransform(Plant.Side() ? TEXT("foot_r") : TEXT("foot_l"));
        const auto Toe=Outside.TransformPosition(FVector(15,0,-13.4657));
        if (!Loaded) { LastBrace=Toe; ++Turns; }
        ++Loaded;
        Drift=FMath::Max(Drift,FVector::Dist2D(LastBrace,Toe));
        if (FMath::Abs(Plant.Time)<.01)
        {
            const double Width=(Outside.GetLocation().Y-Body.Hip.Y)*FMath::Sign(Plant.Entry);
            HighestPlant=FMath::Max(HighestPlant,Body.Hip.Z);
            Narrowest=FMath::Min(Narrowest,Width);
            UE_LOG(LogTemp,Display,TEXT("Lab plant %d: frame %d, hip %.2f, width %.2f, toe height %.2f, drift %.2f"),
                Turns,Frames,Body.Hip.Z,Width,Toe.Z,Drift);
        }
    }
    else Loaded=0;
    const auto& Handle=Racket->GetComponentTransform();
    const auto Centre=Handle.TransformPosition(FVector(Tennis::Racquet::PalmToCenter,0,0));
    GripError=FMath::Max3(GripError,FVector::Dist(Centre,Grip.Racket),
        FVector::Dist(Handle.GetUnitAxis(EAxis::Y),Grip.Face)*Tennis::Racquet::InnerLong);
}

void FMovementLab::Report(const Tennis::RecordedRally& Animation) const
{
    UE_LOG(LogTemp,Display,TEXT("Movement Lab: %d frames, %d searches, %d sprint selections, path %.3f cm, skeleton %.3f cm, grip %.3f cm"),
        Frames,Animation.Searches,Animation.Sprints,PathError,BodyError,GripError);
    UE_LOG(LogTemp,Display,TEXT("Lab: %d turns, %d recorded cuts, %d split steps, loaded foot drift %.2f cm"),
        Turns,Animation.Cuts,Animation.SplitSteps,Drift);
    if (Turns==3 && Animation.Cuts>=3 && Drift<2 && HighestPlant<78 && Narrowest>35 && Animation.SplitSteps &&
        Animation.Searches && Animation.Sprints && BodyError<.1 && GripError<.1 && PathError<1.)
    {
        UE_LOG(LogTemp,Display,TEXT("Movement Lab passed"));
    }
    else
    {
        UE_LOG(LogTemp,Error,TEXT("Movement Lab failed"));
    }
}
