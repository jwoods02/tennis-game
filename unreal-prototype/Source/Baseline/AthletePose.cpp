#include "RecordedRally.h"
#include "ContinuousCapture.h"
#include "PlayerKinematics.h"

namespace Tennis
{
namespace
{
struct TakePose
{
    FVector P[21]{};
    FQuat Racket=FQuat::Identity;

    TakePose(const MotionClip& C,double Time)
    {
        const double Frame=FMath::Clamp(C.Center+Time*C.Hz,0.,double(C.Count-1));
        const int I=FMath::Min(FMath::FloorToInt(Frame),C.Count-2);
        const double T=Frame-I;
        const auto& A=C.Frames[I];
        const auto& B=C.Frames[I+1];
        for (int K=0;K<21;++K) P[K]=FMath::Lerp(A.Joint(K),B.Joint(K),T);
        Racket=FQuat::Slerp(A.Racket(),B.Racket(),T);
    }

    void RunThrough(const Practice& G,double Time)
    {
        const auto& Plan=G.Motion.Plan;
        const auto& Bank=*G.Settings.Athletes;
        const auto& Shot=Bank.Clips[Plan.Shot];
        const FVector Adjustment=(Shot.Position(Time*Plan.Rate)*(1.-Plan.PathScale)).GetClampedToMaxSize2D(13.);
        for (int Foot : {0,1})
        {
            const double Support=1.-FMath::SmoothStep(14.,21.,P[13+Foot].Z);
            for (int I : {13,15,17}) P[I+Foot]+=Adjustment*Support;
        }
        if (Plan.TravelWeight<=0) return;
        const auto Run=TakePose(Bank.Clips[Plan.Stride],Time*Plan.StrideRate);
        const auto Turn=FQuat(FVector::UpVector,FMath::DegreesToRadians(Plan.StrideYaw));
        const double Weight=Plan.TravelWeight;
        const FVector Hip=(P[9]+P[10])*.5;
        const FVector Change=((Run.P[9]+Run.P[10])*.5-Hip)*Weight;
        for (int I=0;I<21;++I)
        {
            if (I<9 || I>18) P[I]+=Change;
            else P[I]=FMath::Lerp(P[I],Turn.RotateVector(Run.P[I]),Weight);
        }
    }
};

void ShiftBody(HumanPose& Body,FVector Shift)
{
    Body.Hip+=Shift;
    Body.Chest+=Shift;
    Body.Head+=Shift;
    for (int I : {0,1})
    {
        Body.Shoulder[I]+=Shift;
        Body.Elbow[I]+=Shift;
        Body.Wrist[I]+=Shift;
        Body.Thigh[I]+=Shift;
        Body.Knee[I]=BendPoint(Body.Thigh[I],Body.Ankle[I],Body.Knee[I],42.572,40.197).Key;
    }
}

void ShapeSwing(const Practice& G,const MotionClip& C,double T,HumanPose& Body,FQuat& Shaft)
{
    const auto& Plan=G.Motion.Plan;
    const bool TwoHanded=G.Side<0 && G.Return!=Stroke::Slice;
    const double Compact=Plan.Form==StrokeForm::Crowded || Plan.Form==StrokeForm::Block ? 1. :
        G.Controlled ? .68*FMath::SmoothStep(0.,.12,G.Swing) : 0.;
    const double Gather=FMath::SmoothStep(-.51,-.28,T)*(1.-FMath::SmoothStep(-.17,-.04,T));
    const double Load=Gather*G.Balance*(1.-Plan.TravelWeight);
    const double Lean=Plan.Form==StrokeForm::Stretch ? G.Side*7. : 0.;
    const double Reach=FMath::SmoothStep(-.21,-.04,T)*(1.-FMath::SmoothStep(.045,.27,T));
    ShiftBody(Body,{0,Lean*Reach,-Load*(1.4+4.1*G.Charge)});
    const double Lift=G.Return==Stroke::Lob ? FMath::Clamp(T*58.,-11.,18.) : 0.;
    const double Slice=G.Return==Stroke::Slice ? FMath::Clamp(-T*60.,-13.,11.) : 0.;
    const double Truncate=.29*Compact*(Gather+FMath::SmoothStep(.055,.21,T)*(1.-FMath::SmoothStep(.24,.48,T)));
    for (int I=TwoHanded ? 0 : 1;I<2;++I)
    {
        Body.Wrist[I]=FMath::Lerp(Body.Wrist[I],Body.Chest+FVector(34,G.Side*35.,-14.),Truncate);
        Body.Wrist[I].Z+=(Lift+Slice)*(1.-FMath::SmoothStep(.28,.5,FMath::Abs(T)));
    }
    if (G.Racket.Normal.IsNearlyZero() || FMath::Abs(T)>.18) return;
    const auto& R=G.Racket;
    const auto At=C.Frames[MotionClip::Center].Racket();
    const FVector Face=(R.Normal|At.GetAxisY())>0 ? R.Normal : -R.Normal;
    const FQuat Strike=FRotationMatrix::MakeFromXY(R.Axis,Face).ToQuat();
    const double Weight=1.-FMath::SmoothStep(.014,.165,FMath::Abs(T));
    const FQuat Correction=FQuat::Slerp(FQuat::Identity,Strike*At.Inverse(),Weight);
    Shaft=(Correction*Shaft).GetNormalized();
    const FVector Palm=Body.Wrist[1]+Body.HandDirection[1]*8.5;
    const FVector Anchor=R.Centre-R.Axis*Racquet::PalmToCenter;
    const FVector Reference=G.Player-Plan.Path(*G.Settings.Athletes,T)+C.Palm;
    const FVector Fit=Palm+(Anchor-Reference)*Weight;
    const FVector Sweep=R.Centre+R.Velocity*T-Shaft.GetAxisX()*Racquet::PalmToCenter;
    const double Impact=1.-FMath::SmoothStep(.003,.027,FMath::Abs(T));
    Body.Wrist[1]=FMath::Lerp(Fit,Sweep,Impact)-Body.HandDirection[1]*8.5;
}

void LookAtBall(const Practice& G,HumanPose& Body)
{
    if (G.State!=Phase::Incoming && G.State!=Phase::Outgoing) return;
    const double Since=G.Motion.PhaseTime(G);
    const double Follow=G.State==Phase::Incoming ? 1. : FMath::SmoothStep(.07,.33,Since);
    const FVector To=(G.B.P-Body.Head).GetSafeNormal();
    const FRotator Facing=To.Rotation();
    const double Yaw=FMath::Clamp(FMath::UnwindDegrees(Facing.Yaw),-83.,83.);
    const double Pitch=FMath::Clamp(Facing.Pitch,-34.,14.);
    Body.Look=FQuat::Slerp(Body.Look,FRotator(Pitch,Yaw,0).Quaternion(),.62*Follow);
}
}

void RecordedRally::AdvanceAthlete(const Practice& G,int32 Point)
{
    const auto& M=G.Motion;
    const auto& Plan=M.Plan;
    const auto& Bank=*G.Settings.Athletes;
    const auto& Plant=G.TurnPlant;
    const double Phase=M.PhaseTime(G);
    const double ShotWeight=M.StrokeWeight(G);
    const bool Early=Plan.Valid() && (G.Holding || G.Committed) && Phase< -Plan.Lead;
    const bool Reset=Feed!=Point || !AthleteAction;
    if (Reset)
    {
        Feed=Point;
        AthleteAction.Emplace();
        Playing=INDEX_NONE;
        LastPlant=1;
    }
    auto& A=AthleteAction.GetValue();
    int Next=INDEX_NONE;
    double Sample=0., Weight=0., Carry=0.;
    if (Plant.Active() && Plant.Time<LastPlant)
    {
        const double Side=Plant.Side() ? 1. : -1.;
        const auto& Centre=Bank.Clips[M.Pivot].At(0.);
        const FVector Ankle=Centre.Joint(13+Plant.Side());
        const double Width=FMath::Clamp(FMath::Abs(Ankle.Y),36.,45.);
        Brace={G.Player.X+FMath::Clamp(Ankle.X,-17.,17.)+14.+G.Velocity.X*Plant.Duration*.4,
            Plant.StopY+Side*(Width+3.),0};
    }
    LastPlant=Plant.Time;
    if (ShotWeight>.16 || (Early && !Plant.Active() && M.Split==INDEX_NONE))
    {
        Next=Plan.Shot;
        Weight=ShotWeight;
        Sample=FMath::Max(-.635,Phase*Plan.Rate);
        Carry=.62*(1.-Weight)*FMath::SmoothStep(-1.10,-.56,Phase)*(1.-FMath::SmoothStep(-.37,-.18,Phase));
    }
    else if (Plant.Active())
    {
        Next=M.Pivot;
        const double Out=M.Reversing ? .24 : .155;
        const double Time=M.Reversing ? Plant.Time : FMath::Min(.048,Plant.Time);
        Sample=Time*M.TurnRate;
        Weight=FMath::SmoothStep(-Plant.Duration,-.085,Plant.Time)*(1.-FMath::SmoothStep(Out-.15,Out,Plant.Time));
    }
    else if (M.Split!=INDEX_NONE)
    {
        Next=M.Split;
        Sample=M.SplitTime;
        Weight=FMath::SmoothStep(-.18,-.044,Sample)*(1.-FMath::SmoothStep(.096,.23,Sample));
    }
    if (Next==INDEX_NONE)
    {
        Playing=INDEX_NONE;
        A.Weight=FMath::Max(0.f,A.Weight-float(10.*Step));
        A.Contact=A.Carry=0;
        return;
    }
    const auto& Clip=Bank.Clips[Next];
    const bool Stroke=Clip.Kind<=MotionKind::Cut;
    if (Next!=Playing)
    {
        if (Clip.Kind==MotionKind::Split) ++SplitSteps;
        if (Clip.Kind==MotionKind::Cut) ++Cuts;
        if (Stroke && Plan.Stride!=INDEX_NONE) ++Sprints;
        StartAlpha=Playing==INDEX_NONE ? 0. : A.Weight;
        BlendAge=0.;
        Playing=Next;
        for (int I=0;I<Points;++I) FromJoints[I]=Joints[I];
        FromSupport=Grip.SupportGrip;
        if (StartAlpha>0) PreviousRacket=FRotationMatrix::MakeFromXY(Grip.Axis,Grip.Face).ToQuat();
    }
    BlendAge+=Step;
    auto Pose=TakePose(Clip,Sample);
    if (Stroke) Pose.RunThrough(G,Phase);
    const double Fade=FMath::SmoothStep(0.,.136,BlendAge);
    const double Contact=Stroke ? 1.-FMath::SmoothStep(.037,.14,FMath::Abs(Phase)) : 0.;
    const double Blend=FMath::Max(Fade,Contact);
    A.Weight=FMath::Max(Contact,FMath::Lerp(StartAlpha,Weight,Blend));
    A.Carry=Carry*Fade;
    A.Time=Sample+.72;
    A.Contact=Contact;
    A.Brace=Brace;
    const double Mix=StartAlpha>0. ? Blend : 1.;
    FVector World[Points];
    for (int I=0;I<Points;++I)
    {
        Joints[I]=FMath::Lerp(FromJoints[I],Pose.P[I],Mix);
        World[I]=Joints[I]+G.Player;
    }
    Body=PoseFromJoints(World,Clips->ShoePitch);
    FQuat Frame=FQuat::Slerp(PreviousRacket,Pose.Racket,Mix);
    if (Stroke) ShapeSwing(G,Clip,Phase,Body,Frame);
    LookAtBall(G,Body);
    const bool Back=Stroke && Clip.Side<0 && Clip.Kind!=MotionKind::Cut;
    const double TwoHands=Back ? 1.-FMath::SmoothStep(.17,.41,Phase) : 0.;
    Grip.SupportGrip=FMath::Lerp(FromSupport,TwoHands,Mix);
    Grip.Axis=Frame.GetAxisX();
    Grip.Face=Frame.GetAxisY();
    HoldRecordedRacket(Body,Grip);
}
}
