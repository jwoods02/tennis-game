#include "MovementLab.h"
#include "Athlete.h"
#include "AthleteSurface.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/PlayerController.h"
#include "PoseSearch/PoseSearchDatabase.h"
#include "PoseSearch/PoseSearchDerivedData.h"
#include "PoseSearch/PoseSearchIndex.h"
#include "UnrealClient.h"

bool FMovementLab::Start(AActor& Owner,UMaterialInterface* Kit)
{
    auto* Mesh=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/MovementStudy/MovementPlayer.MovementPlayer"));
    Database=LoadObject<UPoseSearchDatabase>(nullptr,TEXT("/Game/MovementStudy/StepDatabase.StepDatabase"));
    Sequence=LoadObject<UAnimSequence>(nullptr,TEXT("/Game/MovementStudy/CourtSteps.CourtSteps"));
    if (!Mesh || !Database || !Sequence || Mesh->GetSkeleton()!=Sequence->GetSkeleton()) return false;
#if WITH_EDITOR
    using namespace UE::PoseSearch;
    const auto Built=FAsyncPoseSearchDatabasesManagement::RequestAsyncBuildIndex(Database,
        ERequestAsyncBuildFlag::NewRequest | ERequestAsyncBuildFlag::WaitForCompletion);
    if (Built!=EAsyncBuildIndexResult::Success) return false;
#endif
    const auto& Index=Database->GetSearchIndex();
    if (!Index.GetNumPoses() || Index.GetPoseValues(0).Num()!=15) return false;
    Reset();
    Player=NewObject<USkeletalMeshComponent>(&Owner);
    Player->SetSkeletalMesh(Mesh);
    Player->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Player->SetWorldLocation(Body.Player);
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
    CheckFrame=FParse::Param(FCommandLine::Get(),TEXT("LabCheck")) ? 0 : -1;
    TraceSteps=FParse::Param(FCommandLine::Get(),TEXT("TraceSteps"));
    if (CheckFrame>=0)
    {
        double Error=0;
        for (int I=0;I<Index.GetNumPoses();I+=11)
        {
            const double Time=Database->GetRealAssetTime(I);
            const auto Values=Index.GetPoseValues(I);
            const auto Root=Sequence->ExtractRootTrackTransform(FAnimExtractContext(Time),nullptr);
            for (int J=0;J<2;++J)
            {
                const auto Later=Sequence->ExtractRootTrackTransform(FAnimExtractContext(Time+.16*(J+1)),nullptr);
                const FVector Indexed(Values[J*3],Values[J*3+1],Values[J*3+2]);
                Error=FMath::Max(Error,FVector::Dist(Indexed,Later.GetRelativeTransform(Root).GetLocation()));
            }
        }
        UE_LOG(LogTemp,Display,TEXT("Lab maximum indexed displacement error %.3f cm"),Error);
        CheckValid=Error<1.;
    }
    UE_LOG(LogTemp,Display,TEXT("Movement Lab ready with %d indexed poses"),Index.GetNumPoses());
    return true;
}

void FMovementLab::Reset()
{
    Body=Tennis::Practice{};
    Body.Settings.Values[int(Tennis::Setting::Movement)]=2;
    Body.RunCap=500;
    Feet.Reset(Body);
    Remainder=0;
    Current=Previous={};
    Blend=1;
    Moving=false;
    SearchIn=0;
}

void FMovementLab::Select()
{
    const double Speed=Body.Velocity.Size2D();
    const bool Travel=Speed>30 || !Stick.IsNearlyZero();
    if (!Travel && !Moving) return;
    FCourtPassage Next;
    if (Travel)
    {
        auto Future=Body;
        for (int I=0;I<38;++I) Future.Move(Stick);
        const FVector Near=Future.Player-Body.Player;
        for (int I=0;I<39;++I) Future.Move(Stick);
        const FVector Far=Future.Player-Body.Player;
        const auto& Index=Database->GetSearchIndex();
        const auto Left=Player->GetSocketTransform(TEXT("foot_l"),RTS_Component).GetLocation();
        const auto Right=Player->GetSocketTransform(TEXT("foot_r"),RTS_Component).GetLocation();
        const auto Hand=Player->GetSocketTransform(TEXT("hand_r"),RTS_Component).GetLocation();
        double Best=BIG_NUMBER;
        for (int I=0;I<Index.GetNumPoses();++I)
        {
            const auto Values=Index.GetPoseValues(I);
            auto Point=[&](int J){ return FVector(Values[J],Values[J+1],Values[J+2]); };
            const FVector Path=Point(3);
            const double Limit=Far.X<-FMath::Abs(Far.Y) ? .5 : 1.05;
            const double Angle=FMath::Clamp(FMath::Atan2((Path^Far).Z,Path|Far),-Limit,Limit);
            const FQuat Turn(FVector::UpVector,Angle);
            const double Rate=FMath::Clamp(Far.Size2D()/FMath::Max(12.,Path.Size2D()),.65,1.26);
            const double Time=Database->GetRealAssetTime(I);
            const bool Continue=Moving && FMath::Abs(Time-Current.Time)<.045;
            double Score=FVector::DistSquared2D(Near,Turn.RotateVector(Point(0))*Rate)
                +FVector::DistSquared2D(Far,Turn.RotateVector(Path)*Rate)
                +.42*(FVector::DistSquared(Left,Turn.RotateVector(Point(6)))+FVector::DistSquared(Right,Turn.RotateVector(Point(9))))
                +.12*FVector::DistSquared(Hand,Turn.RotateVector(Point(12)))
                +450*Angle*Angle+1800*FMath::Square(1.-Rate)-(Continue ? 950 : 0);
            if (Moving && Time<Current.Time-.045 && Time>Current.Time-.32) Score+=3500;
            if (Score>=Best) continue;
            Best=Score;
            Next={Time,Time+.32,Rate,Angle};
        }
        if (Moving && FMath::Abs(Next.Time-Current.Time)<.05 && FMath::Abs(Next.Turn-Current.Turn)<.25)
        {
            Current.End=Next.End;
            Current.Rate=Next.Rate;
            return;
        }
    }
    Moving=Travel;
    Previous=Current;
    Current=Next;
    Blend=0;
    ++Changes;
}

void FMovementLab::Update(APlayerController& Controller,ACameraActor& Camera,double Delta)
{
    auto Press=[&](FKey Key,FKey Pad)
    {
        return Controller.WasInputKeyJustPressed(Key) || Controller.WasInputKeyJustPressed(Pad);
    };
    if (Press(EKeys::R,EKeys::Gamepad_FaceButton_Left)) Reset();
    if (Press(EKeys::C,EKeys::Gamepad_FaceButton_Top)) Close=!Close;
    if (Press(EKeys::B,EKeys::Gamepad_FaceButton_Right)) Racket->ToggleVisibility();
    if (Press(EKeys::H,EKeys::Gamepad_Special_Right)) ShowControls=!ShowControls;
    Stick=FVector(Controller.GetInputAnalogKeyState(EKeys::Gamepad_LeftY),
        Controller.GetInputAnalogKeyState(EKeys::Gamepad_LeftX),0);
    Stick.X+=int(Controller.IsInputKeyDown(EKeys::W))-int(Controller.IsInputKeyDown(EKeys::S));
    Stick.Y+=int(Controller.IsInputKeyDown(EKeys::D))-int(Controller.IsInputKeyDown(EKeys::A));
    Stick=Stick.Size()<.14 ? FVector::ZeroVector : Stick.GetClampedToMaxSize(1.);
    if (CheckFrame>=0)
    {
        Delta=1./60;
        if (CheckFrame==380) Reset();
        Close=CheckFrame>=380;
        const int Frame=CheckFrame%380;
        Stick=FVector::ZeroVector;
        if (Frame>=30 && Frame<90) Stick.Y=1;
        if (Frame>=90 && Frame<190) Stick.Y=-1;
        if (Frame>=230 && Frame<285) Stick.X=.75;
        if (Frame>=285 && Frame<330) Stick.X=-1;
        if (Close) Stick.Y*=-1;
    }
    const auto& Position=Body.Player;
    const auto& Velocity=Body.Velocity;
    Stick.X*=Stick.X>0 ? .72 : .52;
    if ((Position.X<=-Tennis::BackLimit && Stick.X<0) || (Position.X>=-655 && Stick.X>0)) Stick.X=0;
    if (FMath::Abs(Position.Y)>=550 && Stick.Y*Position.Y>0) Stick.Y=0;
    Delta=FMath::Min(.05,Delta);
    Age+=Delta;
    Remainder+=Delta;
    while (Remainder>=Tennis::Step)
    {
        Body.Move(Stick);
        Feet.Advance(Body,Stick);
        Remainder-=Tennis::Step;
    }
    auto Advance=[Delta](FCourtPassage& Clip)
    {
        Clip.Time+=Clip.Rate*Delta;
        Clip.Time=Clip.End==.8 ? FMath::Fmod(Clip.Time,.8) : FMath::Min(Clip.Time,Clip.End);
    };
    Advance(Current);
    Advance(Previous);
    Blend=FMath::Min(1.,Blend+Delta/.14);
    SearchIn-=Delta;
    if (Blend>=1 && (SearchIn<=0 || (!Moving && !Stick.IsNearlyZero())))
    {
        Select();
        SearchIn=.14;
    }
    Player->SetWorldLocation(Body.Player);
    CastChecked<UCourtAnimInstance>(Player->GetAnimInstance())->Sample(Sequence,Previous,Current,FMath::SmoothStep(0.,1.,Blend),Feet.Stance(Body));
    Player->TickAnimation(0,false);
    Player->RefreshBoneTransforms();
    const FVector Eye=Close ? Position+FVector(-445,135,180) : FVector(FMath::Min(-1840.,Position.X-420),Position.Y*.51,345);
    const FVector Target=Close ? Position+FVector(0,0,85) : FVector(Position.X+68,Position.Y*.77,72);
    Camera.GetCameraComponent()->SetFieldOfView(Close ? 60 : 66);
    Camera.SetActorLocationAndRotation(Eye,(Target-Eye).Rotation());
    if (Press(EKeys::M,EKeys::Gamepad_DPad_Down))
    {
        Mark=Age;
        UE_LOG(LogTemp,Display,TEXT("Lab mark %.2f position %s stick %s speed %.1f clip %.3f"),Age,
            *Position.ToString(),*Stick.ToString(),Velocity.Size(),Current.Time);
    }
    if (CheckFrame>=0) Check();
}

FString FMovementLab::Status() const
{
    return FString::Printf(TEXT("MOVEMENT    /    %.1f m/s%s"),
        Body.Velocity.Size()*.01,Age-Mark<1.2 ? TEXT("    /    Marked") : TEXT(""));
}

void FMovementLab::Check()
{
    const auto& Position=Body.Player;
    const auto& Velocity=Body.Velocity;
    const int Frame=CheckFrame%380;
    const double Side=CheckFrame<380 ? 1. : -1.;
    const auto Hip=Player->GetSocketTransform(TEXT("pelvis"));
    const auto L=Player->GetSocketTransform(TEXT("foot_l")).TransformPosition(FVector(15,0,-13.4657));
    const auto R=Player->GetSocketTransform(TEXT("foot_r")).TransformPosition(FVector(15,0,-13.4657));
    if (TraceSteps)
    {
        const auto KL=Player->GetSocketLocation(TEXT("calf_l"));
        const auto KR=Player->GetSocketLocation(TEXT("calf_r"));
        UE_LOG(LogTemp,Display,TEXT("LegTrace %d %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f"),CheckFrame,Hip.GetLocation().Z,Hip.Rotator().Yaw,KL.X,KL.Y,KL.Z,KR.X,KR.Y,KR.Z);
        UE_LOG(LogTemp,Display,TEXT("FootTrace %d %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f"),CheckFrame,Position.X,Position.Y,Velocity.Y,Current.Time,Blend,L.X,L.Y,L.Z,R.X,R.Y,R.Z);
    }
    if (Frame==24 || Frame==77 || Frame==101 || Frame==108 || Frame==115 || Frame==273 || Frame==320)
        FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/
            FString::Printf(TEXT("Movement%d.png"),CheckFrame)),true,false);
    const auto Hand=Player->GetSocketLocation(TEXT("hand_r"));
    const auto Grip=Player->GetSocketLocation(TEXT("racket"));
    GripError=FMath::Max(GripError,FVector::Dist(Grip,Racket->GetComponentLocation()));
    const double Reach=FVector::Dist(Hand,Grip);
    CheckValid&=Reach>7 && Reach<14 && !Position.ContainsNaN();
    if (Frame>0)
    {
        const FVector Toe[]={L,R};
        double Travel=BIG_NUMBER;
        for (int I=0;I<2;++I)
        {
            if (FMath::Max(Toe[I].Z,LastToe[I].Z)<1.5)
                Travel=FMath::Min(Travel,FVector::Dist2D(Toe[I],LastToe[I]));
            Lift[I]=FMath::Max(Lift[I],Toe[I].Z);
            CheckValid&=Toe[I].Z>-.5;
        }
        if (Travel==BIG_NUMBER) ++Unsupported;
        else Slip+=Travel;
        HipStep=FMath::Max(HipStep,FMath::Abs(Hip.GetLocation().Z-LastHip.Z));
        YawStep=FMath::Max(YawStep,FMath::Abs(FRotator::NormalizeAxis(Hip.Rotator().Yaw-LastYaw)));
    }
    LastToe[0]=L;
    LastToe[1]=R;
    LastHip=Hip.GetLocation();
    LastYaw=Hip.Rotator().Yaw;
    if (Frame==89)
    {
        CheckValid&=Velocity.Y*Side>490;
        TurnStart=Position.Y*Side;
    }
    const auto Outside=Side>0 ? R : L;
    if (Frame==101) Brace=Outside;
    if (Frame>=101 && Frame<=115)
        PlantSlip=FMath::Max(PlantSlip,FVector::Dist(Outside,Brace));
    if (Frame>=90 && Velocity.Y*Side<=0 && TurnStart>0)
    {
        const double Carry=Position.Y*Side-TurnStart;
        CheckValid&=Carry>65 && Carry<100 && (Outside.Y-Position.Y)*Side>15 && Outside.Z<1.5 && LastHip.Z<77;
        TurnStart=0;
        UE_LOG(LogTemp,Display,TEXT("Lab reversal %.1f cm in %d frames, hip %.1f cm"),Carry,Frame-89,LastHip.Z);
    }
    if (Frame==165) CheckValid&=Velocity.Y*Side<-490;
    if (Frame==379)
    {
        UE_LOG(LogTemp,Display,TEXT("Lab support drift %.2f cm, outside foot %.2f cm, unsupported frames %d, peak hip change %.2f cm / %.1f deg, grip error %.3f cm"),
            Slip,PlantSlip,Unsupported,HipStep,YawStep,GripError);
        CheckValid&=!Moving && Velocity.IsNearlyZero() && GripError<1 && Lift[0]>8 && Lift[1]>8;
        CheckValid&=Slip<20 && PlantSlip<2 && Unsupported<12 && HipStep<5 && YawStep<15;
        Slip=PlantSlip=HipStep=YawStep=Lift[0]=Lift[1]=0;
        Unsupported=0;
    }
    if (++CheckFrame==760)
    {
        if (CheckValid && Changes>16)
        {
            UE_LOG(LogTemp,Display,TEXT("Movement Lab passed: %d transitions"),Changes);
        }
        else
        {
            UE_LOG(LogTemp,Error,TEXT("Movement Lab failed"));
        }
        FPlatformMisc::RequestExit(false);
    }
}
