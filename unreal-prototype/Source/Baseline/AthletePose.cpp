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

void FinishSwing(const Practice& G,double T,HumanPose& Body,FQuat& Shaft)
{
    const auto& Plan=G.Motion.Plan;
    const bool Fore=G.Side>0;
    const bool Cut=G.Return==Stroke::Slice;
    const double After=Fore || Cut ? FMath::SmoothStep(.10,.23,T) : FMath::SmoothStep(.073,.17,T);
    if (After<=0.) return;
    const double Open=FMath::SmoothStep(Plan.Exit-.07,Plan.Exit+.095,T);
    const FVector Across=Body.Torso.GetAxisY().GetSafeNormal2D();
    const FVector Forward=Across^FVector::UpVector;
    const FVector Finish=Cut ? FVector(.64,-.6*G.Side,.44) :
        Fore ? FVector(-.20,-.96,.20) : FVector(.03,.62,.80);
    const FVector Line=FMath::Lerp(Finish,FVector(.68,-.42,.78),Open);
    const FVector Target=(Forward*Line.X+Across*Line.Y+FVector::UpVector*Line.Z).GetSafeNormal();
    const FQuat Turn=FQuat::FindBetweenNormals(Shaft.GetAxisX(),Target);
    Shaft=(FQuat::Slerp(FQuat::Identity,Turn,After*(.67+.33*Open))*Shaft).GetNormalized();

    const FVector Palm=Body.Wrist[1]+Body.HandDirection[1]*8.5;
    const FVector Front=Body.Chest+Forward*37.+Across*6.-FVector::UpVector*20.;
    const double Space=FMath::Max(0.,28.-((Palm-Body.Chest)|Forward));
    const FVector Bring=FMath::Lerp(Palm+Forward*Space,Front,Open*.85);
    Body.Wrist[1]+=(Bring-Palm)*After;
    if (Fore || Cut)
    {
        const FVector Under=Body.Chest+Forward*25.-Across*24.-FVector::UpVector*22.;
        const FVector Guide=FMath::Lerp(Under,Front-Across*11.+FVector::UpVector*5.,Open);
        const auto Arm=BendPoint(Body.Shoulder[0],FMath::Lerp(Body.Wrist[0],Guide,.79*After),
            Body.Elbow[0],30.34,26.975);
        Body.Elbow[0]=Arm.Key;
        Body.Wrist[0]=Arm.Value;
        Body.HandDirection[0]=FMath::Lerp(Body.HandDirection[0],Forward,.82*After).GetSafeNormal();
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
    if (T<-.22)
    {
        const auto Across=Body.Torso.GetAxisY().GetSafeNormal2D();
        const auto Forward=Across^FVector::UpVector;
        const FVector Handle=Body.Wrist[1]+Body.HandDirection[1]*8.5-Body.Chest;
        const double Tuck=(1.-FMath::SmoothStep(22.,49.,FMath::Abs(Handle|Across)))*FMath::SmoothStep(.22,.40,-T);
        Body.Wrist[1]+=Forward*(Tuck*FMath::Max(0.,31.-(Handle|Forward)));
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

struct WeightShift
{
    FVector Hips{}, Spine{};

    void Apply(HumanPose& Body,const Pose& Grip,double Amount) const
    {
        const auto Tilt=FRotationMatrix::MakeFromZY(Body.Chest-Body.Hip+Spine*Amount,Body.Torso.GetAxisY()).ToQuat();
        const FVector Move=Hips*Amount;
        const FVector Upper=Move+Tilt.GetAxisZ()*48.-(Body.Chest-Body.Hip);
        for (int I : {0,1})
        {
            const FVector Delta=Upper+(Tilt.GetAxisY()-Body.Torso.GetAxisY())*(I ? 20. : -20.);
            const double Free=I ? 0. : 1.-Grip.SupportGrip;
            Body.Shoulder[I]+=Delta;
            Body.Elbow[I]+=Delta*(.5+.5*Free);
            Body.Wrist[I]+=Delta*Free;
            Body.Thigh[I]+=Move;
            Body.Knee[I]=BendPoint(Body.Thigh[I],Body.Ankle[I],Body.Knee[I],42.572,40.197).Key;
        }
        Body.Hip+=Move;
        Body.Chest+=Upper;
        Body.Head+=Upper;
        Body.Torso=Tilt;
    }
};

FVector Extension(const HumanPose& Body,const Pose& Grip,int I,FVector Shoulder)
{
    const FVector Palm=Body.Wrist[1]+Body.HandDirection[1]*8.5;
    const FVector Handle=Palm+Grip.Axis*(I ? 0. : 9.5);
    const GrippingHand Hand(Shoulder,Body.Wrist[I],Handle,Grip.Axis,Grip.Face,I);
    const FVector Reach=Hand.Wrist-Shoulder;
    return Reach.GetSafeNormal()*FMath::Max(0.,Reach.Size()-55.5)*(I ? 1. : Grip.SupportGrip);
}

WeightShift AtContact(const Practice& G,const MotionClip& C)
{
    auto Centre=TakePose(C,0);
    Centre.RunThrough(G,0);
    auto Body=PoseFromJoints(Centre.P,-9.);
    if (G.Motion.Plan.Form==StrokeForm::Stretch) ShiftBody(Body,FVector(0,G.Side*7.,0));
    Pose Grip;
    Grip.Axis=G.Racket.Axis;
    Grip.Face=G.Racket.Normal;
    Grip.SupportGrip=G.Side<0 && G.Return!=Stroke::Slice ? 1. : 0.;
    Body.Wrist[1]=G.Racket.Centre-G.Motion.ContactRoot-Grip.Axis*Racquet::PalmToCenter-Body.HandDirection[1]*8.5;
    const FVector Spine=Body.Chest-Body.Hip;
    const FVector Across=Body.Torso.GetAxisY();
    WeightShift Fit;
    for (int Pass=0;Pass<5;++Pass)
    {
        const auto Right=FVector::VectorPlaneProject(Across,(Spine+Fit.Spine).GetSafeNormal()).GetSafeNormal();
        const FVector CentreLine=Body.Chest+Fit.Hips+Fit.Spine;
        const FVector Need=Extension(Body,Grip,0,CentreLine-Right*20.)+Extension(Body,Grip,1,CentreLine+Right*20.);
        if (Need.IsNearlyZero(.05)) break;
        const FVector Tilt=(Spine+Fit.Spine+Need).GetSafeNormal()*48.-Spine;
        const FVector Next=Tilt.GetClampedToMaxSize(22.);
        Fit.Hips=(Fit.Hips+(Fit.Spine+Need-Next)*.78).GetClampedToMaxSize(10.);
        Fit.Spine=Next;
    }
    return Fit;
}

void FitReach(HumanPose& Body,const Pose& Grip,double Freedom)
{
    for (int Pass=0;Pass<3;++Pass)
    {
        const auto Need=Extension(Body,Grip,0,Body.Shoulder[0])+Extension(Body,Grip,1,Body.Shoulder[1]);
        if (Need.IsNearlyZero(.05)) return;
        Body.Wrist[1]-=Need*(.68*Freedom);
    }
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
        if (Stroke && Plan.Stride!=INDEX_NONE) ++Sprints;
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
    auto Pose=TakePose(Clip,Sample);
    if (Stroke) Pose.RunThrough(G,Phase);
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
        Joints[I]=FMath::Lerp(FromJoints[I],Pose.P[I],Mix);
        World[I]=Joints[I]+G.Player;
    }
    Body=PoseFromJoints(World,Clips->ShoePitch);
    FQuat Frame=FQuat::Slerp(PreviousRacket,Pose.Racket,Mix);
    if (Stroke)
    {
        ShapeSwing(G,Clip,Phase,Body,Frame);
        FinishSwing(G,Phase,Body,Frame);
    }
    LookAtBall(G,Body);
    const bool Back=(Stroke || Reading) && Clip.Side<0 && Clip.Kind!=MotionKind::Cut;
    const double TwoHands=Back ? 1.-FMath::SmoothStep(.17,.41,Reading ? Sample : Phase) : 0.;
    Grip.SupportGrip=FMath::Lerp(FromSupport,TwoHands,Mix);
    Grip.Axis=Frame.GetAxisX();
    Grip.Face=Frame.GetAxisY();
    const bool Reaching=Stroke && !G.Racket.Normal.IsNearlyZero() && FMath::Abs(Phase)<.225;
    if (Reaching)
    {
        const double Lead=FMath::Clamp(G.Duration,.09,.19);
        const double Push=FMath::SmoothStep(-Lead,-.028,Phase)*(1.-FMath::SmoothStep(.023,.225,Phase));
        AtContact(G,Clip).Apply(Body,Grip,Push);
    }
    if (Stroke || Reading) FitReach(Body,Grip,Reaching ? FMath::SmoothStep(.002,.023,FMath::Abs(Phase)) : 1.);
    else CarryRacket(Body,Grip,G.Velocity.Size2D());
    HoldRecordedRacket(Body,Grip);
}
}
