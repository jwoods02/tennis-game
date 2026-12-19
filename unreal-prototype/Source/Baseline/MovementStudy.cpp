#include "MovementStudy.h"
#include "ContinuousCapture.h"
#include "Skin.h"
#include "Animation/AnimSequence.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"

namespace Tennis
{
bool MovementStudy::Start(UProceduralMeshComponent& Athlete,ContinuousCapture& Clip)
{
    auto* Mesh=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/MovementStudy/CourtAthlete.CourtAthlete"));
    if (!Mesh) return false;
    auto* Owner=Athlete.GetOwner();
    UPrimitiveComponent* Players[]={&Athlete,nullptr,nullptr};
    for (int I=0;I<2;++I)
    {
        auto* Animation=LoadObject<UAnimSequence>(nullptr,I ? TEXT("/Game/MovementStudy/Grounded.Grounded") :
            TEXT("/Game/MovementStudy/Recorded.Recorded"));
        if (!Animation || Animation->GetSkeleton()!=Mesh->GetSkeleton() ||
            !FMath::IsNearlyEqual(Animation->GetPlayLength(),(Clip.SampleCount()-1)/200.,.001)) return false;
        auto* Player=NewObject<USkeletalMeshComponent>(Owner);
        Owner->AddInstanceComponent(Player);
        Player->SetSkeletalMesh(Mesh);
        Player->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Player->SetWorldLocation(FVector(-1250,0,0));
        Player->RegisterComponent();
        Player->SetAnimationMode(EAnimationMode::AnimationSingleNode);
        Player->PlayAnimation(Animation,false);
        Player->Stop();
        Player->SetComponentTickEnabled(false);
        Players[I+1]=Native[I]=Player;
    }
    for (int I=0;I<3;++I)
    {
        auto* Camera=Cameras[I]=NewObject<USceneCaptureComponent2D>(Owner);
        Owner->AddInstanceComponent(Camera);
        Camera->bCaptureEveryFrame=false;
        Camera->bCaptureOnMovement=false;
        Camera->bAlwaysPersistRenderingState=true;
        Camera->CaptureSource=SCS_FinalColorLDR;
        Camera->TextureTarget=NewObject<UTextureRenderTarget2D>(Camera);
        Camera->TextureTarget->InitCustomFormat(640,960,PF_B8G8R8A8,false);
        Camera->PostProcessSettings.bOverride_AutoExposureBias=true;
        Camera->PostProcessSettings.AutoExposureBias=-.85f;
        Camera->ShowFlags.SetMotionBlur(false);
        Camera->ShowFlags.SetTemporalAA(false);
        for (int J=0;J<3;++J) if (J!=I) Camera->HideComponent(Players[J]);
        Camera->RegisterComponent();
    }
    if (FParse::Param(FCommandLine::Get(),TEXT("CompareCheck"))) Clip.CheckFrame=0;
    UE_LOG(LogTemp,Display,TEXT("Movement comparison ready: P07 / %d samples"),Clip.SampleCount());
    return true;
}

UTexture* MovementStudy::Panel(int Index) const
{
    return Cameras[Index]->TextureTarget;
}

void MovementStudy::Update(ContinuousCapture& Clip)
{
    const double Time=Clip.Seconds();
    Progress=Time*200/Clip.SampleCount();
    const auto Body=Clip.BodyAt(Time);
    for (auto* Player : Native)
    {
        Player->SetPosition(Time,false);
        Player->TickAnimation(0,false);
        Player->RefreshBoneTransforms();
    }
    const auto View=Clip.Angle();
    FVector Pivot(Body.Hip.X,Body.Hip.Y,82);
    const bool Close=Clip.FeetView();
    if (Close) Pivot.Z=41;
    for (auto* Camera : Cameras)
    {
        Camera->FOVAngle=Close ? 23 : 31;
        Camera->SetWorldLocationAndRotation(Pivot-View.Vector()*355,View);
        Camera->CaptureSceneDeferred();
    }
    int& CheckFrame=Clip.CheckFrame;
    if (CheckFrame<0) return;
    for (auto* Player : Native)
    {
        const auto Hip=Player->GetBoneLocation(TEXT("pelvis"));
        MaxError=FMath::Max(MaxError,FVector::Dist2D(Hip,Body.Hip));
    }
    for (FName Bone : {FName(TEXT("foot_l")),FName(TEXT("foot_r"))})
    {
        MaxDifference=FMath::Max(MaxDifference,FVector::Dist(Native[0]->GetBoneLocation(Bone),Native[1]->GetBoneLocation(Bone)));
        for (int I=0;I<2;++I)
        {
            const auto Foot=Native[I]->GetSocketTransform(Bone);
            for (double X : {-6.,15.})
                WorstPenetration[I]=FMath::Max(WorstPenetration[I],-Foot.TransformPosition(FVector(X,0,-13.4657)).Z);
        }
    }
    if (CheckFrame==60 || CheckFrame==120)
        FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/
            FString::Printf(TEXT("Comparison%d.png"),CheckFrame)),true,false);
    if (++CheckFrame==Clip.CheckLength)
    {
        UE_LOG(LogTemp,Display,TEXT("Maximum sole penetration in cm: B %.3f, C %.3f"),WorstPenetration[0],WorstPenetration[1]);
        if (MaxError<1 && MaxDifference>.5 && WorstPenetration[1]<WorstPenetration[0])
        {
            UE_LOG(LogTemp,Display,TEXT("Movement comparison passed: max horizontal hip error %.3f cm, max foot difference %.2f cm"),MaxError,MaxDifference);
        }
        else
        {
            UE_LOG(LogTemp,Error,TEXT("Movement comparison failed: hip error %.3f cm, foot difference %.2f cm"),MaxError,MaxDifference);
        }
        FPlatformMisc::RequestExit(false);
    }
}
}
