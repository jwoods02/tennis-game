#include "MovementLab.h"
#include "Athlete.h"
#include "AthleteSurface.h"
#include "Animation/AnimSequence.h"
#include "CourtRig.h"
#include "CourtAnimInstance.h"
#include "TennisAnimInstance.h"
#include "Chooser.h"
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

bool FMovementLab::IndexBaseline(Tennis::RecordedRally::Library& Library)
{
    auto* Database=LoadObject<UPoseSearchDatabase>(nullptr,TEXT("/Game/MovementStudy/StepDatabase.StepDatabase"));
    auto* Sequence=LoadObject<UAnimSequence>(nullptr,TEXT("/Game/MovementStudy/CourtSteps.CourtSteps"));
    if (!Database || !Sequence || Player->GetSkeletalMeshAsset()->GetSkeleton()!=Sequence->GetSkeleton()) return false;
#if WITH_EDITOR
    using namespace UE::PoseSearch;
    const auto Built=FAsyncPoseSearchDatabasesManagement::RequestAsyncBuildIndex(Database,
        ERequestAsyncBuildFlag::NewRequest | ERequestAsyncBuildFlag::WaitForCompletion);
    if (Built!=EAsyncBuildIndexResult::Success) return false;
#endif
    const auto& Index=Database->GetSearchIndex();
    if (!Index.GetNumPoses() || Index.GetPoseValues(0).Num()!=15) return false;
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

UTennisAnimInstance* FMovementLab::GraphInstance() const
{
    return Native && Player ? Cast<UTennisAnimInstance>(Player->GetAnimInstance()) : nullptr;
}

bool FMovementLab::SetupGraph(bool Athlete)
{
    auto* Instance=GraphInstance();
    if (!Instance) return false;
    Instance->Chooser=LoadObject<UChooserTable>(nullptr,Athlete ? TEXT("/Game/MovementStudy/ChooseAthlete.ChooseAthlete") :
        TEXT("/Game/MovementStudy/ChooseFootwork.ChooseFootwork"));
    if (!Instance->Chooser) return false;
    if (!Far)
    {
        for (const TCHAR* Label : {TEXT("ReadyDB"),TEXT("RecoveryDB"),TEXT("ChaseDB")})
        {
            const FString Asset=FString(Athlete ? TEXT("Athlete") : TEXT(""))+Label;
            const TCHAR* Name=*Asset;
            auto* DB=LoadObject<UPoseSearchDatabase>(nullptr,*FString::Printf(TEXT("/Game/MovementStudy/%s.%s"),Name,Name));
            if (!DB) return false;
#if WITH_EDITOR
            using namespace UE::PoseSearch;
            const auto Built=FAsyncPoseSearchDatabasesManagement::RequestAsyncBuildIndex(DB,
                ERequestAsyncBuildFlag::NewRequest | ERequestAsyncBuildFlag::WaitForCompletion);
            if (Built!=EAsyncBuildIndexResult::Success) return false;
#endif
            if (!DB->GetSearchIndex().GetNumPoses()) return false;
            UE_LOG(LogTemp,Display,TEXT("Tennis graph %s: %d poses"),Name,DB->GetSearchIndex().GetNumPoses());
        }
    }
    UE_LOG(LogTemp,Display,TEXT("Tennis graph ready for %s"),Far ? TEXT("opponent") : TEXT("player"));
    return true;
}

bool FMovementLab::Start(AActor& Owner,UMaterialInterface* Kit,Tennis::RecordedRally::Library& Library,bool Opponent)
{
    Checking=FParse::Param(FCommandLine::Get(),TEXT("LabCheck"));
    Far=Opponent;
    Native=Library.NativeGraph;
    const TCHAR* Model=Library.AthleteGraph ?
        (Far ? TEXT("/Game/MovementStudy/AthleteOpponent.AthleteOpponent") : TEXT("/Game/MovementStudy/AthletePlayer.AthletePlayer")) :
        (Far ? TEXT("/Game/MovementStudy/MatchOpponent.MatchOpponent") : TEXT("/Game/MovementStudy/MovementPlayer.MovementPlayer"));
    auto* Mesh=LoadObject<USkeletalMesh>(nullptr,Model);
    const TCHAR* Graph=Library.AthleteGraph ? TEXT("/Game/MovementStudy/ABP_Athlete.ABP_Athlete_C") :
        TEXT("/Game/MovementStudy/ABP_Tennis.ABP_Tennis_C");
    auto* Class=Native ? LoadClass<UTennisAnimInstance>(nullptr,Graph) :
        UCourtAnimInstance::StaticClass();
    if (!Class || !Mesh || (!Library.AthleteGraph && !Far && !Library.LoadRuns())) return false;
    Player=NewObject<USkeletalMeshComponent>(&Owner);
    Player->SetSkeletalMesh(Mesh);
    Player->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Player->SetAnimInstanceClass(Class);
    if (Far) Player->SetWorldRotation(FRotator(0,180,0));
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

    return Native ? SetupGraph(Library.AthleteGraph) : IndexBaseline(Library);
}

double FMovementLab::SoleHeight(int Side) const
{
    const auto Foot=Player->GetSocketTransform(Side ? TEXT("foot_r") : TEXT("foot_l"));
    return FMath::Min(Foot.TransformPosition(FVector(15,0,-13.4657)).Z,Foot.TransformPosition(FVector(-6,0,-13.4657)).Z);
}

bool FMovementLab::Warmup(FVector& Stick) const
{
    if (!Checking || Frames>=270) return false;
    Stick=FVector(0,Frames<18 ? 0. : Frames<72 ? 1. : Frames<160 ? -1. : Frames<214 ? 1. : 0.,0);
    return true;
}

void FMovementLab::Draw(Tennis::RecordedRally& Animation,const Tennis::Practice& Game,double Delta)
{
    if (Native)
    {
        Player->SetWorldLocation(Far ? -Game.Player : Game.Player);
        auto* Instance=GraphInstance();
        if (PreviousPoint!=INDEX_NONE && Animation.PointNumber()!=PreviousPoint) Instance->InitializeAnimation();
        Instance->Drive(Game,Animation,Delta);
        Player->TickAnimation(Delta,false);
        Player->RefreshBoneTransforms();
        auto& Pose=Animation.RenderedPose.Emplace();
        auto Joint=[&](FName Bone){ return Player->GetSocketTransform(Bone,RTS_Component).GetLocation(); };
        Pose.Shoulders[0]=Joint(TEXT("upperarm_l"));
        Pose.Shoulders[1]=Joint(TEXT("upperarm_r"));
        Pose.Ankles[0]=Joint(TEXT("foot_l"));
        Pose.Ankles[1]=Joint(TEXT("foot_r"));
        Pose.Palms[0]=Joint(TEXT("finger_2_0_l"));
        Pose.Palms[1]=Joint(TEXT("finger_2_0_r"));
        if (Checking)
        {
            ++Frames;
            CheckGraph(Animation,Game);
        }
        PreviousPoint=Animation.PointNumber();
        return;
    }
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

void FMovementLab::CheckGraph(const Tennis::RecordedRally& Animation,const Tennis::Practice& Game)
{
    auto* Instance=GraphInstance();
    FString Database;
    int Entries=0;
    float Time=0;
    const bool Valid=Instance->Inspect(Database,Entries,Time);
    History=FMath::Max(History,Entries);
    if (Instance->ActionWeight>.95) ++Actions;
    else if (!Valid) ++Invalid;
    else if (Database.EndsWith(TEXT("ReadyDB"))) ++Ready;
    else if (Database.EndsWith(TEXT("ChaseDB"))) ++Chase;
    else if (Database.EndsWith(TEXT("RecoveryDB"))) ++Recovery;
    else ++Invalid;

    const auto Hip=Player->GetSocketLocation(TEXT("pelvis"));
    const auto Hand=Player->GetSocketLocation(TEXT("hand_r"));
    const auto& Handle=Racket->GetComponentTransform();
    if (Hip.ContainsNaN() || Handle.ContainsNaN() || Hip.Z<42 || Hip.Z>130 || FVector::Dist(Hand,Handle.GetLocation())>17) ++Invalid;
    const double Step=FVector::Dist(Hip,PreviousHip);
    if (Frames>1 && Animation.PointNumber()==PreviousPoint) MaxStep=FMath::Max(MaxStep,Step);
    else if (Frames>1) UE_LOG(LogTemp,Log,TEXT("Graph %d court reset %.2f cm"),int(Far),Step);
    PreviousHip=Hip;
    const auto& Plant=Game.TurnPlant;
    if (!Far && Game.State==Tennis::Phase::Free && Plant.Time>=-.085 && Plant.Time<=.08)
    {
        const auto Outside=Player->GetSocketTransform(Plant.Side() ? TEXT("foot_r") : TEXT("foot_l"));
        const auto Toe=Outside.TransformPosition(FVector(15,0,-13.4657));
        if (!Loaded) { LastBrace=Toe; ++Turns; }
        ++Loaded;
        Drift=FMath::Max(Drift,FVector::Dist2D(LastBrace,Toe));
    }
    else Loaded=0;
    if (Animation.GraphAction().Contact>.999 && FMath::Abs(Game.Swing-Game.Duration)<.018)
    {
        const auto Centre=Handle.TransformPosition(FVector(Tennis::Racquet::PalmToCenter,0,0));
        const auto Goal=Far ? FRotator(0,180,0).RotateVector(Animation.Grip.Racket) : Animation.Grip.Racket;
        GripError=FMath::Max(GripError,FVector::Dist(Goal,Centre));
        ++Contacts;
    }
    if (Game.Settings.Athletes && FParse::Param(FCommandLine::Get(),TEXT("AthleteTrace")))
    {
        FString Sample;
        auto Record=[&](FVector V)
        {
            Sample+=FString::Printf(TEXT(" %.2f %.2f %.2f"),V.X,V.Y,V.Z);
        };
        Record(Hip);
        Record(Player->GetSocketLocation(TEXT("head")));
        for (const TCHAR* Bone : {TEXT("foot_l"),TEXT("foot_r")})
        {
            const FTransform Boot=Player->GetSocketTransform(Bone);
            Record(Boot.TransformPosition(FVector(15,0,-13.4657)));
            Record(Boot.TransformPosition(FVector(-6,0,-13.4657)));
        }
        for (const TCHAR* Bone : {TEXT("upperarm_l"),TEXT("upperarm_r"),TEXT("hand_l"),TEXT("hand_r")})
            Record(Player->GetSocketLocation(Bone));
        Record(Handle.GetLocation());
        Record(Handle.TransformPosition(FVector(Tennis::Racquet::PalmToCenter,0,0)));
        Record(Handle.GetRotation().GetAxisY());
        for (const TCHAR* Bone : {TEXT("thigh_l"),TEXT("calf_l"),TEXT("foot_l"),TEXT("thigh_r"),TEXT("calf_r"),
            TEXT("foot_r"),TEXT("lowerarm_l"),TEXT("lowerarm_r")})
            Record(Player->GetSocketLocation(Bone));
        const auto& M=Game.Motion;
        UE_LOG(LogTemp,Log,TEXT("AthletePose %d %d %d %d %.4f %.3f %.1f %d %d%s"),int(Far),Frames,
            Animation.PointNumber(),int(M.Action),M.PhaseTime(Game),Instance->ActionWeight,Game.Velocity.Size2D(),
            M.Plan.Shot,M.Support,*Sample);
    }
    if (Frames%30==0)
        UE_LOG(LogTemp,Log,TEXT("GraphPose %d %d %s %.3f %.3f %.3f %.3f %.3f"),int(Far),Frames,*Database,Time,
            Instance->ActionWeight,Hip.Z,Player->GetSocketLocation(TEXT("foot_l")).Z,Player->GetSocketLocation(TEXT("foot_r")).Z);
}

bool FMovementLab::GraphPassed(const Tennis::RecordedRally& Animation) const
{
    UE_LOG(LogTemp,Display,TEXT("Graph %d: %d frames, ready %d recovery %d chase %d action %d history %d, invalid %d, contacts %d, grip %.3f cm, plants %d drift %.3f cm, hip step %.2f"),
        int(Far),Frames,Ready,Recovery,Chase,Actions,History,Invalid,Contacts,GripError,Turns,Drift,MaxStep);
    return Ready && Recovery && Chase && Actions && History>=3 && MaxStep<25 && !Invalid && Contacts && GripError<.5 &&
        !Animation.Searches && (Far || (Turns==3 && Drift<2 && Animation.SplitSteps));
}
