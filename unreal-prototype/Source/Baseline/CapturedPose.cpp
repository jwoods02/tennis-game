#include "BaselineGameMode.h"
#include "Athlete.h"

void ABaselineGameMode::ApplyMotion(Tennis::Pose& P,int Frame)
{
    TArray<FString> Fields;
    MotionFrames[Frame].ParseIntoArray(Fields,TEXT(","),false);
    if (Fields.Num()!=40) return;
    const double Weight=FMath::Clamp(FCString::Atod(*Fields[0]),0.,1.);
    if (Weight==0 && !bHybrid) return;
    FVector J[13];
    for (int i=0;i<13;++i)
    {
        J[i]=FVector(FCString::Atod(*Fields[1+3*i]),FCString::Atod(*Fields[2+3*i]),FCString::Atod(*Fields[3+3*i]));
        if (J[i].ContainsNaN() || J[i].Size()>180) return;
    }
    // The camera loses the running player's far side after impact.
    const bool Backhand=Game.Side<0;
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
    const FVector Delta=((Backhand ? Both : RightTarget)-P.Hands[1]).GetClampedToMaxSize(48.)*(Trust*Free*(bHybrid ? .48 : .75));
    P.Hands[1]+=Delta;
    P.Racket+=Delta;
    if (Backhand || FVector::Dist(P.Hands[0],P.Hands[1]-Delta+P.Axis*8)<1.) P.Hands[0]+=Delta;
    else P.Hands[0]=FMath::Lerp(P.Hands[0],P.Hip+J[4],Trust*.72);
    for (int i=0;i<2;++i)
    {
        const int Base=1+6*i;
        P.Shoulders[i]=P.Chest+Across*(i ? 20 : -20);
        P.Shoulders[i].Z+=Trust*FMath::Clamp(J[Base+1].Z-J[0].Z,-7.,7.);
        const FVector Reach=P.Hands[i]-P.Shoulders[i];
        P.Shoulders[i]+=Reach.GetSafeNormal()*FMath::Clamp(Reach.Size()-54.,0.,4.)*(1-Free);
        P.Elbows[i]=FMath::Lerp(P.Elbows[i],P.Hip+J[Base+2],Trust*(bHybrid ? .42 : .68));
        if (bHybrid) continue;
        P.Knees[i]=FMath::Lerp(P.Knees[i],P.Hip+J[Base+4],Trust*.74);
        // A planted foot belongs to the simulation; only steer airborne feet.
        const double Lift=FMath::SmoothStep(8.,13.,P.Ankles[i].Z);
        const FVector Offset=P.Hip+J[Base+5]-P.Ankles[i];
        P.Ankles[i]+=FVector(Offset.X,Offset.Y,0).GetClampedToMaxSize(16.)*(Trust*Lift);
    }
    if (!bHybrid) return;
    if (Frame && Frame!=30)
    {
        // Transport the string bed around the shaft without a roll flip near vertical.
        const FQuat Rotation=FQuat::FindBetweenNormals(LastAxis,P.Axis);
        const FVector Transported=Rotation.RotateVector(LastFace);
        const double Roll=FMath::Atan2((Transported^P.Face)|P.Axis,Transported|P.Face);
        const double Limit=.28+.18*(1-Free);
        P.Face=FQuat(P.Axis,FMath::Clamp(Roll,-Limit,Limit)).RotateVector(Transported);
    }
    LastFace=P.Face;
    LastAxis=P.Axis;
}
