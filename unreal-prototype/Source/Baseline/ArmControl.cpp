#include "ArmControl.h"
#include "Athlete.h"

namespace
{
using V=FVector;
using Q=FQuat;

double Positive(double X)
{
    return X>2. ? X : FMath::Square(FMath::Max(0.,X+2))*.125;
}
}

void Tennis::ArmTrajectory::Joint::Observe(V Position)
{
    Velocity=Valid ? Position-Last : V::ZeroVector;
    Last=Position;
    Valid=true;
}

void Tennis::ArmTrajectory::Advance(Pose& P,const DriveMotion& Drive)
{
    V Handle=P.Hands[1];
    const double T=Drive.Frame;
    const double Entry=FMath::SmoothStep(-23.,-12.,T)*(1-FMath::SmoothStep(-4.,-.4,T));
    const double Exit=FMath::SmoothStep(2.,9.,T)*(1-FMath::SmoothStep(18.,32.,T));
    if (P.Capture>0)
    {
        const V Spine=(P.Chest-P.Hip).GetSafeNormal();
        const V Across=V::VectorPlaneProject(P.Shoulders[1]-P.Shoulders[0],Spine).GetSafeNormal();
        const V Ahead=Across^Spine;
        const V Outside(0,Drive.Wing,0);
        const double Coop=P.SupportGrip;
        const V Relative=Handle-P.Hip;
        const double Height=Relative.Z;
        const double Gate=Entry*P.Capture;
        const double Margin=FMath::Lerp(28.,30.,Coop)+3.*(1-FMath::SmoothStep(16.,30.,Height));
        const V Guide=Outside*Positive(Margin-(Relative|Outside));
        const double Overhead=FMath::SmoothStep(2.,13.,T)*(1-FMath::SmoothStep(21.,33.,T));
        Handle+=Guide.GetClampedToMaxSize(12.)*Gate;
        Handle.Z+=Positive(2.+10.*Coop-Height)*Gate;
        if (Drive.Wing<0)
        {
            const double Room=Positive(59.-((Handle-P.Hip)|Spine));
            Handle+=Spine*Room*Overhead*P.Capture;
            const double Chest=Positive(18.-((Handle-P.Hip)|Ahead));
            Handle+=Ahead*Chest*Overhead*P.Capture;
        }
        if (Drive.Wing>0)
        {
            const double Wrap=FMath::SmoothStep(4.,12.,T)*(1-FMath::SmoothStep(23.,34.,T))*P.Capture;
            const V ElbowRoom=P.Chest+Ahead*30.-Across*6.-Spine*18.;
            P.Hands[0]=FMath::Lerp(P.Hands[0],ElbowRoom,.94*Exit*P.Capture);
            const double Tuck=FMath::SmoothStep(-13.,-6.,T)*(1.-FMath::SmoothStep(1.,7.,T));
            const V Opposite=P.Chest+Ahead*28.-Across*23.+Spine*2.;
            P.Hands[0]=FMath::Lerp(P.Hands[0],Opposite,Tuck*Drive.Jam*P.Capture);
            const V Strings=Handle+P.Axis*Racquet::PalmToCenter-P.Hip;
            const double Around=FMath::SmoothStep(37.,64.,Strings|Spine);
            const double Clear=Positive(51.+6*Drive.Flat+(Strings|Across));
            Handle-=Across*(FMath::Min(9.,Clear)*(1-Around)*Wrap);
            const double Rise=Positive(69.-(Strings|Spine));
            Handle+=Spine*(FMath::Min(8.,Rise)*Around*Wrap);
            const V Change=-Across*(1-Around)*FMath::Min(14.,Clear*.7)
                +Spine*Around*FMath::Min(14.,Rise*.9);
            const V Direction=(P.Axis+Change*(Wrap/Racquet::PalmToCenter)).GetSafeNormal();
            P.Face=Q::FindBetweenNormals(P.Axis,Direction).RotateVector(P.Face);
            P.Axis=Direction;
            const double High=FMath::SmoothStep(13.,19.,T)*(1.-FMath::SmoothStep(23.,29.,T));
            Handle+=Spine*(4.*High*(1.-FMath::SmoothStep(19.,32.,(Handle-P.Chest)|Ahead)));
            const double Open=FMath::SmoothStep(13.,20.,T)*(1.-FMath::SmoothStep(26.,33.,T));
            const V Free=P.Hands[0]-P.Chest;
            P.Hands[0]+=Open*(Ahead*Positive(22.-(Free|Ahead))-Spine*Positive(12.+(Free|Spine)));
            const V Line=(P.Hands[0]-P.Shoulders[0]).GetSafeNormal();
            const V Low=V::VectorPlaneProject((-Ahead*10.-Across*8.-Spine*24.),Line).GetSafeNormal();
            P.ArmPlane[0]=FMath::Lerp(P.ArmPlane[0],Low,.87*Exit).GetSafeNormal();
        }
    }
    if (Drive.Wing<0 && Drive.Cut>0.)
    {
        const V Spine=(P.Chest-P.Hip).GetSafeNormal();
        const V Across=V::VectorPlaneProject(P.Shoulders[1]-P.Shoulders[0],Spine).GetSafeNormal();
        const V Ahead=Across^Spine;
        const V Cradle=Handle+P.Axis*21.3+P.Face*8.+(P.Face^P.Axis)*1.8;
        const double Prep=Drive.Cut*FMath::SmoothStep(-52.,-34.,T)*(1.-FMath::SmoothStep(-27.,-13.,T));
        const V Delta=Ahead*(Prep*Positive(23.-((Cradle-P.Shoulders[0])|Ahead)));
        Handle+=Delta;
        P.Hands[0]+=Delta;
        P.Hands[1]+=Delta;
    }
    const Q Frame=FRotationMatrix::MakeFromXZ(P.Axis,P.Face).ToQuat();
    V Socket[2]{};
    for (int i=0;i<2;++i)
    {
        const double Incline=FMath::DegreesToRadians(12.71+(i ? -P.GripDiagonal : P.TopDiagonal));
        const double Roll=FMath::DegreesToRadians(i ? P.GripRoll : P.TopRoll);
        const double Fit=i ? P.GripFit : P.Capture*P.SupportGrip;
        const V Offset(10.48*FMath::Sin(Incline)-Fit*.65,(i ? 1 : -1)*(2.7+Fit*.1),10.48*FMath::Cos(Incline));
        Socket[i]=P.Shoulders[i]+Frame.RotateVector(Q(V::ForwardVector,Roll).RotateVector(Offset))-P.Axis*(i ? 0. : 9.5);
    }
    const bool Both=P.SupportGrip>.98;
    for (int Pass=0;Pass<6;++Pass)
    {
        const V Start=Handle;
        for (int i=Both ? 0 : 1;i<2;++i)
        {
            const V Line=Handle-Socket[i];
            const double Length=Line.Size();
            const double Distance=FMath::Clamp(Length,21.,59.5);
            if (Length!=Distance) Handle=Socket[i]+Line.GetSafeNormal()*Distance;
        }
        if (V::DistSquared(Start,Handle)<.0001) break;
    }
    if (P.HitWeight>0.)
    {
        const V Guide=P.StringPath-P.Axis*Tennis::Racquet::PalmToCenter;
        Handle+=(Guide-Handle).GetClampedToMaxSize(14.)*(P.HitWeight*(1.-.68*Drive.Jam));
    }
    P.Hands[0]+=(Handle-P.Hands[1])*P.SupportGrip;
    if (P.SupportGrip>0 && P.SupportGrip<1 && Drive.Wing<0 && Drive.Cut<.01)
    {
        const V PalmOut=Q(P.Axis,FMath::DegreesToRadians(P.TopRoll-90.)).RotateVector(P.Face);
        P.Hands[0]+=PalmOut*(8.*P.SupportGrip*(1-P.SupportGrip));
    }
    P.Hands[1]=Handle;
    P.Racket=Handle+P.Axis*Tennis::Racquet::PalmToCenter;
    Tennis::FitGrippedArms(P,Drive,*this);
}

FVector Tennis::ConstrainElbow(const Pose& P,V Shoulder,V Destination,V Pole,V Finger,V Palm,int Arm,V OtherElbow,V OtherWrist,V History,double Dt)
{
    const bool Free=!Arm && P.SupportGrip<.98;
    const V Axis=(Destination-Shoulder).GetSafeNormal();
    const V Radial=(Finger^Palm).GetSafeNormal();
    const double LowerArm=26.975+(Free ? 10.48 : 0.);
    const double Distance=FMath::Clamp(V::Dist(Destination,Shoulder),FMath::Abs(LowerArm-30.34)+.01,30.33+LowerArm);
    const double Mid=(FMath::Square(30.34)-FMath::Square(LowerArm)+Distance*Distance)/(2*Distance);
    const V Center=Shoulder+Axis*Mid;
    const double Radius=FMath::Sqrt(FMath::Max(0.,FMath::Square(30.34)-Mid*Mid));
    const V Spine=(P.Chest-P.Hip).GetSafeNormal();
    const V Side=V::VectorPlaneProject(P.Shoulders[1]-P.Shoulders[0],Spine).GetSafeNormal();
    const V Front=Side^Spine;
    auto Depth=[&](V Point)
    {
        const V Local=Point-P.Hip;
        const double Height=Local|Spine;
        const double Vertical=FMath::Max3(0.,-Height,Height-44.);
        const double Width=25.+4.4*FMath::SmoothStep(18.,43.,Height);
        return FMath::Max(0.,1.-FMath::Sqrt(FMath::Square((Local|Front)/21.)+
            FMath::Square((Local|Side)/Width)+FMath::Square(Vertical/14.)));
    };
    auto Apart=[](V A,V B,V C,V D,double Gap)
    {
        V M,N;
        FMath::SegmentDistToSegmentSafe(A,B,C,D,M,N);
        return FMath::Square(FMath::Max(0.,Gap-V::Dist(M,N)));
    };
    const V Rim=P.Hands[1]+P.Axis*20;
    auto Contact=[&](V Point)
    {
        const V Separation=Point-P.Racket;
        const double X=Separation|P.Axis;
        const double Z=Separation|P.Face;
        const double Y=Separation|(P.Face^P.Axis);
        const double Bound=FMath::Square(X/23.)+FMath::Square(Y/20.)+FMath::Square(Z/8.);
        return FMath::Square(FMath::Max(0.,1.-Bound));
    };
    auto Cost=[&](double Angle)
    {
        const V Candidate=Q(Axis,Angle).RotateVector(Pole);
        const V Elbow=Center+Candidate*Radius;
        const V Lower=(Destination-Elbow).GetSafeNormal();
        const V Wrist=Free ? Elbow+Lower*26.975 : Destination;
        const double Proximity=FMath::Max3(Depth(Elbow),Depth(FMath::Lerp(Elbow,Wrist,.35)),Depth(FMath::Lerp(Elbow,Wrist,.68)));
        const double Fold=Free ? 0 : FMath::Max(0.,.49-(Finger|Lower));
        const double Spread=Free ? 0 : FMath::Max(0.,FMath::Abs(Radial|Lower)-.47);
        const double Inside=FMath::Max(0.,-((Elbow-P.Hip)|Side)*(Arm ? 1. : -1.));
        const double Travel=History.IsNearlyZero() ? 0 : (Candidate-History).Size();
        const double Step=FMath::Max(.1,Dt*16.);
        const double Acceleration=FMath::Max(0.,Travel-Step);
        const double DepthPenalty=FMath::Max(Proximity,Depth(FMath::Lerp(Shoulder,Elbow,.72))*.5);
        double Score=Angle*Angle+1300*DepthPenalty*DepthPenalty+16*Fold*Fold+5*Spread*Spread+.011*Inside*Inside
            +.25*Travel*Travel+3.*Acceleration*Acceleration;
        if (Arm)
        {
            Score+=.44*(Apart(Elbow,Wrist,OtherElbow,OtherWrist,9.6)
                +Apart(Elbow,Wrist,P.Shoulders[0],OtherElbow,11.)
                +Apart(Shoulder,Elbow,OtherElbow,OtherWrist,11.));
        }
        else if (Free)
        {
            const V UpperA=FMath::Lerp(Shoulder,Elbow,.33), UpperB=FMath::Lerp(Shoulder,Elbow,.72);
            Score+=42*(Contact(UpperA)+Contact(UpperB)+Contact(Elbow)+Contact(FMath::Lerp(Elbow,Wrist,.5))+Contact(Wrist));
            Score+=.42*(Apart(Shoulder,Elbow,Rim,P.Racket,9.)+Apart(Elbow,Wrist,Rim,P.Racket,8.));
        }
        else
        {
            Score+=.36*Apart(Elbow,Wrist,P.Hands[1],P.Hands[1]-P.Axis*4,8.);
        }
        return Score;
    };
    double Best=0, Score=Cost(0);
    if (Score<.012) return Pole;
    auto Try=[&](double Angle)
    {
        const double Candidate=Cost(Angle);
        if (Candidate<Score)
        {
            Best=Angle;
            Score=Candidate;
        }
    };
    for (int j=1;j<=16;++j)
    {
        Try(j*.19);
        Try(-j*.19);
    }
    for (double StepSize : {.09,.045,.0225})
    {
        const double Start=Best;
        Try(Start-StepSize);
        Try(Start+StepSize);
    }
    return Q(Axis,Best).RotateVector(Pole);
}
