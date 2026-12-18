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
    Player=NewObject<USkeletalMeshComponent>(&Owner);
    Player->SetSkeletalMesh(Mesh);
    Player->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Player->SetWorldLocation(Position);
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
    UE_LOG(LogTemp,Display,TEXT("Movement Lab ready with %d indexed poses"),Index.GetNumPoses());
    return true;
}

void FMovementLab::Reset()
{
    Position=FVector(-1250,0,0);
    Velocity=FVector::ZeroVector;
    Current=Previous={};
    Blend=1;
    Moving=false;
    SearchIn=0;
}

void FMovementLab::Select()
{
    const double Speed=Velocity.Size2D();
    const bool Travel=Speed>30 || !Stick.IsNearlyZero();
    if (!Travel && !Moving) return;
    FCourtPassage Next;
    if (Travel)
    {
        const FVector Desired=Stick*430;
        const FVector Near=FMath::Lerp(Velocity,Desired,.35)*.16;
        const FVector Far=FMath::Lerp(Velocity,Desired,.65)*.32;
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
            const double Angle=FMath::Clamp(FMath::Atan2((Path^Far).Z,Path|Far),-1.25,1.25);
            const FQuat Turn(FVector::UpVector,Angle);
            const double Rate=FMath::Clamp(Far.Size2D()/FMath::Max(12.,Path.Size2D()),.65,1.26);
            const double Time=Database->GetRealAssetTime(I);
            const bool Continue=Moving && FMath::Abs(Time-Current.Time)<.045;
            double Score=FVector::DistSquared2D(Near,Turn.RotateVector(Point(0))*Rate)
                +FVector::DistSquared2D(Far,Turn.RotateVector(Path)*Rate)
                +.42*(FVector::DistSquared(Left,Turn.RotateVector(Point(6)))+FVector::DistSquared(Right,Turn.RotateVector(Point(9))))
                +.12*FVector::DistSquared(Hand,Turn.RotateVector(Point(12)))
                +450*Angle*Angle+1800*FMath::Square(1.-Rate)-(Continue ? 950 : 0);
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
    if (Press(EKeys::SpaceBar,EKeys::Gamepad_FaceButton_Bottom)) Quick=!Quick;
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
        Quick=CheckFrame>=380;
        Close=Quick;
        const int Frame=CheckFrame%380;
        Stick=FVector::ZeroVector;
        if (Frame>=30 && Frame<90) Stick.Y=1;
        if (Frame>=90 && Frame<190) Stick.Y=-1;
        if (Frame>=230 && Frame<285) Stick.X=.75;
        if (Frame>=285 && Frame<330) Stick.X=-1;
    }
    if ((Position.X<=-1600 && Stick.X<0) || (Position.X>=-710 && Stick.X>0)) Stick.X=0;
    if (FMath::Abs(Position.Y)>=540 && Stick.Y*Position.Y>0) Stick.Y=0;
    Delta=FMath::Min(.05,Delta);
    Age+=Delta;
    const FVector Desired=Stick*430;
    const bool Braking=(Velocity|Desired)<Velocity.SizeSquared();
    const double Force=Braking ? (Quick ? 1720 : 1120) : (Quick ? 1420 : 950);
    Velocity+=(Desired-Velocity).GetClampedToMaxSize(Delta*Force);
    Position+=Velocity*Delta;
    if (Position.X<-1600 || Position.X>-710) Velocity.X=0;
    if (FMath::Abs(Position.Y)>540) Velocity.Y=0;
    Position.X=FMath::Clamp(Position.X,-1600.,-710.);
    Position.Y=FMath::Clamp(Position.Y,-540.,540.);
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
    Player->SetWorldLocation(Position);
    CastChecked<UCourtAnimInstance>(Player->GetAnimInstance())->Sample(Sequence,Previous,Current,FMath::SmoothStep(0.,1.,Blend));
    Player->TickAnimation(0,false);
    Player->RefreshBoneTransforms();
    const FVector Eye=Close ? Position+FVector(-445,135,180) : FVector(FMath::Min(-1840.,Position.X-420),Position.Y*.51,345);
    const FVector Target=Close ? Position+FVector(0,0,85) : FVector(Position.X+68,Position.Y*.77,72);
    Camera.GetCameraComponent()->SetFieldOfView(Close ? 60 : 66);
    Camera.SetActorLocationAndRotation(Eye,(Target-Eye).Rotation());
    if (Press(EKeys::M,EKeys::Gamepad_DPad_Down))
    {
        Mark=Age;
        UE_LOG(LogTemp,Display,TEXT("Lab mark %.2f %s position %s stick %s speed %.1f clip %.3f"),Age,
            Quick ? TEXT("B") : TEXT("A"),*Position.ToString(),*Stick.ToString(),Velocity.Size(),Current.Time);
    }
    if (CheckFrame>=0) Check();
}

FString FMovementLab::Status() const
{
    return FString::Printf(TEXT("MOVEMENT    /    %s    /    %.1f m/s%s"),Quick ? TEXT("B") : TEXT("A"),
        Velocity.Size()*.01,Age-Mark<1.2 ? TEXT("    /    Marked") : TEXT(""));
}

void FMovementLab::Check()
{
    const int Frame=CheckFrame%380;
    if (Frame==24 || Frame==77 || Frame==115 || Frame==273 || Frame==320)
        FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/
            FString::Printf(TEXT("Movement%d.png"),CheckFrame)),true,false);
    const auto Hand=Player->GetSocketLocation(TEXT("hand_r"));
    const auto Grip=Player->GetSocketLocation(TEXT("racket"));
    GripError=FMath::Max(GripError,FVector::Dist(Grip,Racket->GetComponentLocation()));
    const double Reach=FVector::Dist(Hand,Grip);
    CheckValid&=Reach>7 && Reach<14 && !Position.ContainsNaN();
    const auto Left=Player->GetSocketLocation(TEXT("foot_l"));
    const auto Right=Player->GetSocketLocation(TEXT("foot_r"));
    MaxLift=FMath::Max(MaxLift,FMath::Abs(Left.Z-Right.Z));
    if (Frame==59)
    {
        if (Quick) CheckValid&=Position.Y>StartDistance+20;
        StartDistance=Position.Y;
    }
    if (Frame==89)
    {
        TurnStart=Position.Y;
        CheckValid&=FMath::IsNearlyEqual(Velocity.Y,430.);
    }
    if (Frame>=90 && Velocity.Y<=0 && TurnStart>0)
    {
        if (Quick) CheckValid&=Position.Y<TurnStart+Carry-20;
        Carry=Position.Y-TurnStart;
        TurnStart=0;
        UE_LOG(LogTemp,Display,TEXT("Lab %s first half-second %.1f cm, reversal %.1f cm in %d frames"),
            Quick ? TEXT("B") : TEXT("A"),StartDistance,Carry,Frame-89);
    }
    if (Frame==180) CheckValid&=Velocity.Y<-420;
    if (Frame==273) CheckValid&=Velocity.X>300;
    if (Frame==379) CheckValid&=!Moving && Velocity.IsNearlyZero() && MaxLift>6 && GripError<1;
    if (++CheckFrame==760)
    {
        UE_LOG(LogTemp,Display,TEXT("Lab foot height difference %.2f cm, attachment error %.3f cm"),MaxLift,GripError);
        if (CheckValid && Changes>16)
        {
            UE_LOG(LogTemp,Display,TEXT("Movement Lab passed: %d transitions"),Changes);
        }
        FPlatformMisc::RequestExit(false);
    }
}
