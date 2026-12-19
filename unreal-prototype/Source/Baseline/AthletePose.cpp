#include "RecordedRally.h"
#include "ContinuousCapture.h"
#include "PlayerKinematics.h"

namespace Tennis
{
namespace
{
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

FVector CarryAxis(FVector Right,double Speed)
{
    const auto Forward=Right^FVector::UpVector;
    const double Run=FMath::SmoothStep(155.,441.,Speed);
    return (Forward*.67+Right*FMath::Lerp(-.48,.35,Run)+FVector::UpVector*(.75-.38*Run)).GetSafeNormal();
}

void CarryRacket(HumanPose& Body,Pose& Grip,double Speed)
{
    const auto Right=Body.Torso.GetAxisY().GetSafeNormal2D();
    const auto Forward=Right^FVector::UpVector;
    const double Run=FMath::SmoothStep(155.,441.,Speed);
    const double Pump=FMath::Clamp(((Body.Wrist[1]-Body.Chest)|Forward)/45.,-1.,1.);
    const FVector Hand=Body.Chest+Forward*FMath::Lerp(38.,22.+14.*Pump,Run)+
        Right*FMath::Lerp(6.,30.,Run)-FVector::UpVector*(21.+Run*(7.-6.*Pump));
    const FVector Aim=CarryAxis(Right,Speed);
    const FVector Face=FVector::VectorPlaneProject(Right,Aim).GetSafeNormal();
    Grip.Axis=Aim;
    Grip.Face=Face;
    Grip.SupportGrip=1.-FMath::SmoothStep(118.,262.,Speed);
    Body.HandDirection[1]=Forward;
    Body.Wrist[1]=Hand-Forward*8.5;
    Body.Elbow[1]=Body.Shoulder[1]+Forward*8.+Right*11.-FVector::UpVector*26.;
    const FVector Guide=Body.Chest+Forward*33.-Right*16.-FVector::UpVector*13.;
    Body.Wrist[0]=FMath::Lerp(Guide,Body.Wrist[0],.83*Run);
    Body.Wrist[0].Z=FMath::Max(Body.Wrist[0].Z,Body.Hip.Z+4.);
    const FVector Pole=FMath::Lerp(Body.Shoulder[0]+Forward*8.-Right*9.-FVector::UpVector*23.,Body.Elbow[0],Run);
    const auto Arm=BendPoint(Body.Shoulder[0],Body.Wrist[0],Pole,30.34,26.975);
    Body.Elbow[0]=Arm.Key;
    Body.Wrist[0]=Arm.Value;
    const auto Forearm=(Arm.Value-Arm.Key).GetSafeNormal();
    Body.HandDirection[0]=FMath::Lerp(Body.HandDirection[0],Forearm,.72*Run).GetSafeNormal();
    Body.Look=FQuat::Slerp(Body.Look,FQuat::Identity,.54);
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
    bool Reading=false;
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
        Sample=FMath::Max(-.706,Phase*Plan.Rate);
        const double Coil=G.Controlled ? .62 : .84;
        Carry=Coil*(1.-Weight)*FMath::SmoothStep(-1.08,-.63,Phase)*(1.-FMath::SmoothStep(-.37,-.18,Phase));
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
    else if (G.State==Phase::Incoming && !G.Holding && !G.Committed && M.Preview!=INDEX_NONE &&
        G.ContactIn()>.02 && G.ContactIn()<.72)
    {
        Reading=true;
        Next=M.Preview;
        const double Help=G.Assist ? .001*G.Settings.Help.Preparation : 0.;
        const double T=1.-FMath::SmoothStep(.16,.58+Help,G.ContactIn());
        Carry=.66*T*FMath::SmoothStep(.02,.114,G.ContactIn());
        Sample=-.57+.33*T;
    }
    if (Next==INDEX_NONE)
    {
        Playing=INDEX_NONE;
        A.Weight=FMath::Max(0.f,A.Weight-float(10.*Step));
        A.Contact=A.Carry=0;
        return;
    }
    const auto& Clip=Bank.Clips[Next];
    const bool Stroke=Clip.Kind<=MotionKind::Cut && !Reading;
    if (Next!=Playing)
    {
        if (Clip.Kind==MotionKind::Split) ++SplitSteps;
        if (Clip.Kind==MotionKind::Cut) ++Cuts;
        if (Stroke && Plan.Form==StrokeForm::Running) ++Sprints;
        StartAlpha=A.Weight;
        BlendAge=0.;
        Playing=Next;
        for (int I=0;I<Points;++I) FromJoints[I]=Joints[I];
        FromSupport=Grip.SupportGrip;
        if (StartAlpha>0)
        {
            PreviousRacket=FRotationMatrix::MakeFromXY(Grip.Axis,Grip.Face).ToQuat();
            // Enter the stroke from the fitted carry, including the arm holding the handle.
            for (int I : {0,1})
            {
                FromJoints[5+I]=FromJoints[3+I]+(Body.Elbow[I]-Body.Shoulder[I]);
                FromJoints[7+I]=FromJoints[5+I]+(Body.Wrist[I]-Body.Elbow[I]);
                FromJoints[19+I]=FromJoints[7+I]+(I ? Grip.Hand-Body.Wrist[I] : Body.HandDirection[I]*8.5);
            }
        }
    }
    BlendAge+=Step;
    FVector Markers[Points];
    const FQuat Racket=Clip.Sample(Sample,Markers);
    const double Fade=FMath::SmoothStep(0.,.136,BlendAge);
    const double Closing=FMath::SmoothStep(0.,.068,BlendAge);
    const double Contact=Stroke ? Closing*(1.-FMath::SmoothStep(.037,.14,FMath::Abs(Phase))) : 0.;
    const double Blend=FMath::Max(Fade,Contact);
    A.Weight=FMath::Max(Contact,FMath::Lerp(StartAlpha,Weight,Blend));
    A.Carry=Carry*Fade;
    A.Time=Sample+.72;
    A.Contact=Contact;
    A.Brace=Brace;
    A.Origin=G.Player;
    const double Mix=StartAlpha>0. ? Blend : 1.;
    FVector World[Points];
    for (int I=0;I<Points;++I)
    {
        Joints[I]=FMath::Lerp(FromJoints[I],Markers[I],Mix);
        World[I]=Joints[I]+G.Player;
    }
    Body=PoseFromJoints(World,Clips->ShoePitch);
    FQuat Frame=FQuat::Slerp(PreviousRacket,Racket,Mix);
    if (Stroke && !G.Racket.Normal.IsNearlyZero()) M.Arc.Apply(Phase,Body,Frame);
    LookAtBall(G,Body);
    const bool Back=(Stroke || Reading) && Clip.Side<0 && Clip.Kind!=MotionKind::Cut;
    const double TwoHands=Back ? 1.-FMath::SmoothStep(.052,.21,Reading ? Sample : Phase) : 0.;
    Grip.SupportGrip=FMath::Lerp(FromSupport,TwoHands,Mix);
    Grip.Axis=Frame.GetAxisX();
    Grip.Face=Frame.GetAxisY();
    if (!Stroke && !Reading) CarryRacket(Body,Grip,G.Velocity.Size2D());
    HoldRecordedRacket(Body,Grip,Stroke || Reading);
}
}
