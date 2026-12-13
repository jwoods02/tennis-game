#include "BaselineGameMode.h"
#include "ArmControl.h"
#include "Athlete.h"
#include "Components/SkeletalMeshComponent.h"
#include "Misc/FileHelper.h"

bool ABaselineGameMode::LoadTrack(int Stroke,TArray<FMotionFrame>& Frames) const
{
    const FString File=FPaths::ProjectSavedDir()/FString::Printf(TEXT("Capture/stroke%d.csv"),Stroke);
    TArray<FString> Lines;
    Frames.Reset();
    if (!FFileHelper::LoadFileToStringArray(Lines,*File) || Lines.Num()!=60)
    {
        UE_LOG(LogTemp,Warning,TEXT("Using game pose: missing track %s"),*File);
        return false;
    }
    for (const FString& Line : Lines)
    {
        TArray<FString> Fields;
        Line.ParseIntoArray(Fields,TEXT(","),false);
        FMotionFrame& Row=Frames.AddDefaulted_GetRef();
        if (Fields.Num()!=40) continue;
        Row.Weight=FMath::Clamp(FCString::Atod(*Fields[0]),0.,1.);
        Row.Valid=true;
        for (int i=0;i<13;++i)
        {
            Row.Joints[i]=FVector(FCString::Atod(*Fields[1+3*i]),FCString::Atod(*Fields[2+3*i]),FCString::Atod(*Fields[3+3*i]));
            if (Row.Joints[i].ContainsNaN() || Row.Joints[i].Size()>180) Row.Valid=false;
        }
    }
    return true;
}

void ABaselineGameMode::DrawRallyPlayer(bool Far)
{
    const auto& State=Far ? Match.Opponent : Game;
    auto& Prior=History[int(Far)];
    Tennis::Pose Body(State,Accumulator);
    if (bLiveMotion && Rig->GetVisibleFlag())
    {
        const auto& Action=Performance[int(Far)];
        if (Action.Current)
        {
            Body=*Action.Current;
            if (bDemo && bFixedFrames && Action.Clip)
                UE_LOG(LogTemp,Display,TEXT("Optical %d %d %d%s%d %.5f %.5f %d"),
                    Evaluations[int(Far)]+1,int(Far),Action.Clip->Player,
                    Action.Clip->Wing>0 ? TEXT("F") : TEXT("B"),Action.Clip->Shot,Action.SourceFrame,Action.Influence,int(Action.Raw));
        }
        else Motion[int(Far)].Apply(State,Body);
        DrawAthlete(Body,Far);
        Prior.Valid=true;
        return;
    }
    const double Since=State.Swing-State.Duration;
    const bool Preparing=State.State==Tennis::Phase::Incoming && !State.Committed && Since>.64;
    if (Preparing && State.ReleaseIn>.55)
        Prior.Clip=State.Side>0 ? 3 : State.Contact.Z<78 ? 1 :
            FVector::Dist2D(State.Player,State.Setup)>105 ? 2 : 0;
    if (Preparing && (Prior.Clip==3)!=(State.Side>0))
        Prior.Clip=State.Side>0 ? 3 : 0;
    const double T=Preparing ? -State.ReleaseIn-Tennis::Windup : Since;
    const double Intent=Preparing && State.Assist ?
        FMath::Max(FMath::SmoothStep(0.,.18,State.Load),State.Side*State.Anticipation) : 1.;
    const double Blend=Intent*FMath::SmoothStep(-1.,-.58,T)*(1-FMath::SmoothStep(.32,.63,T));
    const int Frame=FMath::Clamp(FMath::RoundToInt(30+30*T),0,59);
    if (Blend>0 && Tracks[Prior.Clip].Num()==60)
        ApplyMotion(Body,Frame,Far,Blend);
    else
    {
        Prior.LastFace=Body.Face;
        Prior.LastAxis=Body.Axis;
    }
    Body.TransferWeight(State);
    if (!Far && !StudyFolder.IsEmpty()) StudyPose(Body);
    DrawAthlete(Body,Far);
    Prior.Valid=true;
}

void ABaselineGameMode::ApplyMotion(Tennis::Pose& P,int Frame,bool Far,double Blend)
{
    auto& Prior=History[int(Far)];
    const auto& State=Far ? Match.Opponent : Game;
    const FMotionFrame& Row=(bRally ? Tracks[Prior.Clip] : MotionFrames)[Frame];
    if (!Row.Valid) return;
    const double Weight=Blend*Row.Weight;
    if (Weight==0 && !bHybrid) return;
    const FVector* J=Row.Joints;
    // The camera loses the running player's far side after impact.
    const bool Backhand=State.Side<0;
    const double Trust=Weight*(Backhand ? 1. : 1-FMath::SmoothStep(29.,34.,double(Frame)));
    const double Free=FMath::SmoothStep(0.,7.,double(FMath::Abs(Frame-30)));
    const auto Yaw=[&](int Left,double Current,double Amount)
    {
        const FVector Line=J[Left+6]-J[Left];
        const double Angle=FMath::RadiansToDegrees(FMath::Atan2(-Line.X,Line.Y));
        return Current+Trust*Amount*FMath::Clamp(FMath::FindDeltaAngleDegrees(Current,Angle),-68.,68.);
    };
    P.Hips=Yaw(1,P.Hips,bHybrid ? .32 : .62);
    P.Turn=Yaw(2,P.Turn,.86);
    const FVector OldHip=P.Hip;
    const double Height=FMath::Clamp(-FMath::Min(J[6].Z,J[12].Z)+8.,72.,94.);
    if (!bHybrid) P.Hip.Z=FMath::Lerp(P.Hip.Z,Height,Trust*(.2+.42*Free));
    const FVector Spine=FMath::Lerp(P.Chest-OldHip,J[0].GetSafeNormal()*48,Trust*.76);
    P.Chest=P.Hip+Spine;
    const FVector Across=FRotator(0,P.Turn+90,0).Vector();
    const FVector RightTarget=P.Hip+J[10];
    const FVector Both=P.Hip+(J[10]+J[4])*.5-P.Axis*4;
    const double ArmTrust=Trust*(1-P.Brace);
    const FVector Delta=((Backhand ? Both : RightTarget)-P.Hands[1]).GetClampedToMaxSize(48.)*(ArmTrust*Free*(bHybrid ? .48 : .75));
    P.Hands[1]+=Delta;
    P.Racket+=Delta;
    const double FreeArm=Backhand ? 0. : Trust*.72;
    P.Hands[0]=FMath::Lerp(P.Hands[0],P.Hip+J[4],FreeArm)+Delta*P.SupportGrip;
    for (int i=0;i<2;++i)
    {
        const int Base=1+6*i;
        P.Shoulders[i]=P.Chest+Across*(i ? 20 : -20);
        P.Shoulders[i].Z+=Trust*FMath::Clamp(J[Base+1].Z-J[0].Z,-7.,7.);
        const FVector Reach=P.Hands[i]-P.Shoulders[i];
        P.Shoulders[i]+=Reach.GetSafeNormal()*FMath::Clamp(Reach.Size()-54.,0.,4.)*(1-Free);
        P.Elbows[i]=FMath::Lerp(P.Elbows[i],P.Hip+J[Base+2],ArmTrust*(bHybrid ? .42 : .68));
        if (bHybrid) continue;
        P.Knees[i]=FMath::Lerp(P.Knees[i],P.Hip+J[Base+4],Trust*.74);
        // A planted foot belongs to the simulation; only steer airborne feet.
        const double Lift=FMath::SmoothStep(8.,13.,P.Ankles[i].Z);
        const FVector Offset=P.Hip+J[Base+5]-P.Ankles[i];
        P.Ankles[i]+=FVector(Offset.X,Offset.Y,0).GetClampedToMaxSize(16.)*(Trust*Lift);
    }
    if (!bHybrid) return;
    if ((bRally ? Prior.Valid : Frame!=0) && Frame!=30)
    {
        // Transport the string bed around the shaft without a roll flip near vertical.
        const FQuat Rotation=FQuat::FindBetweenNormals(Prior.LastAxis,P.Axis);
        const FVector Transported=Rotation.RotateVector(Prior.LastFace);
        const double Roll=FMath::Atan2((Transported^P.Face)|P.Axis,Transported|P.Face);
        const double Limit=.28+.18*(1-Free);
        P.Face=FQuat(P.Axis,FMath::Clamp(Roll,-Limit,Limit)).RotateVector(Transported);
    }
    Prior.LastFace=P.Face;
    Prior.LastAxis=P.Axis;
}
