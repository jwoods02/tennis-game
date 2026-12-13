#include "ArmControl.h"
#include "Grasp.h"
#include "PlayerKinematics.h"
#include "Athlete.h"
#include "LeastSquares.h"

namespace Tennis
{
namespace Gripped
{
using V=FVector;
using Q=FQuat;

constexpr double Upper=30.34, Lower=26.975;
constexpr double FlexScale=.37, SideScale=.28;

struct Socket
{
    V Palm,Finger,Curl,Across;

    Socket(const Pose& P,int Arm)
    {
        const double Sign=Arm ? 1. : -1.;
        const double Roll=FMath::DegreesToRadians(Arm ? P.GripRoll : P.TopRoll);
        const double Slope=FMath::DegreesToRadians(12.71+(Arm ? -P.GripDiagonal : P.TopDiagonal));
        const Q R(V::ForwardVector,Roll);
        Finger=R.RotateVector(V(FMath::Sin(Slope),0,FMath::Cos(Slope)));
        Curl=R.RotateVector(V::RightVector*Sign);
        Across=(Curl^Finger)*Sign;
        const double Fit=Arm ? P.GripFit : P.Capture*P.SupportGrip;
        Palm=Finger*10.48+Curl*(2.7+Fit*.1)-V::ForwardVector*(Fit*.65+(Arm ? 0. : 9.5));
    }

    V Direction(double Flex,double Side) const
    {
        return (Finger*FMath::Cos(Flex)+Curl*FMath::Sin(Flex))*FMath::Cos(Side)+Across*FMath::Sin(Side);
    }
};

struct Chain
{
    V Shoulder{},Elbow{},Wrist{},UpperDir{};
    double Length=0;
};

struct Swing
{
    const Pose& P;
    const double Support;
    const V Spine,Side,Front;
    const Q Racket;
    const Socket Hands[2];
    V Preferred[2]{},Outward[2]{};
    Chain Arms[2];
    V UpperLeg[2]{},Knee[2]{},Ankle[2]{};
    V Center;
    Q Rotation;
    double Anchor=0;

    Swing(const Pose& In,const DriveMotion& Drive)
        :P(In),Support(FMath::SmoothStep(.35,.98,P.SupportGrip)),Spine((P.Chest-P.Hip).GetSafeNormal()),
          Side(V::VectorPlaneProject(P.Shoulders[1]-P.Shoulders[0],Spine).GetSafeNormal()),Front(Side^Spine),
          Racket(FRotationMatrix::MakeFromXZ(P.Axis,P.Face).ToQuat()),Hands{Socket(P,0),Socket(P,1)}
    {
        const double Crowd=Drive.Frame<0 ? Drive.Jam*Support*P.Capture : 0.;
        Anchor=1.-FMath::SmoothStep(0.,4.-2.*Crowd,FMath::Abs(Drive.Frame));
        if (Support<=0.) return;
        for (int i=0;i<2;++i)
        {
            UpperLeg[i]=P.Hip+V(.526,i ? 9.006 : -9.006,-1.451).RotateAngleAxis(P.Hips,V::UpVector);
            Ankle[i]=P.Ankles[i]+V::UpVector*5.4657;
            const V Pole=Drive.Athletic ? P.Knees[i] :
                UpperLeg[i]+FRotator(0,P.FootYaw[i]*.68+P.Hips*.32,0).Vector()*45;
            Knee[i]=BendPoint(UpperLeg[i],Ankle[i],Pole,42.5724,40.1962).Key;
        }
    }

    V Reference(int i,V Wrist) const
    {
        const V Base=P.Shoulders[i];
        const V Line=(Wrist-Base).GetSafeNormal();
        V Pole=V::VectorPlaneProject(P.Elbows[i]-Base,Line).GetSafeNormal();
        const double Distance=FMath::Clamp(V::Dist(Wrist,Base),22.,56.1);
        const double Along=(Upper*Upper-Lower*Lower+Distance*Distance)/(2*Distance);
        return Base+Line*Along+Pole*FMath::Sqrt(FMath::Max(0.,Upper*Upper-Along*Along));
    }

    double Clearance(V Point) const
    {
        const V Local=Point-P.Hip;
        const double Height=Local|Spine;
        const double Vertical=FMath::Max3(0.,-Height,Height-44.);
        const double Width=24.5+3.5*FMath::SmoothStep(18.,43.,Height);
        return FMath::Max(0.,1.-FMath::Sqrt(FMath::Square((Local|Front)/20.)+
            FMath::Square((Local|Side)/Width)+FMath::Square(Vertical/14.)));
    }

    static double Approach(V A,V B,V C,V D,double Gap)
    {
        V M,N;
        FMath::SegmentDistToSegmentSafe(A,B,C,D,M,N);
        return FMath::Max(0.,Gap-V::Dist(M,N));
    }

    double RimClearance(V Point) const
    {
        const V Local=Rotation.UnrotateVector(Point-Center);
        const double X=Local.X-Racquet::PalmToCenter;
        const double Radial=FMath::Sqrt(FMath::Square(X/17.76)+FMath::Square(Local.Y/14.6));
        const double Edge=FMath::Max(0.,Radial-1.)*15.;
        return FMath::Sqrt(Edge*Edge+Local.Z*Local.Z);
    }

    template<int First>
    void Fit(ArmTrajectory& Path)
    {
        using FitType=LeastSquares<First ? 8 : 10,First ? 37 : 72>;
        using Variables=typename FitType::Variables;
        using Errors=typename FitType::Residuals;
        Variables X{};
        for (int j=0;j<6;++j) X[j]=Path.PoseChange[j]*.72;
        auto Clamp=[](int j,double U)
        {
            if (j<6) return FMath::Clamp(U,-3.5,3.5);
            return (j&1) ? FMath::Clamp(U,-.53/SideScale,.67/SideScale)
                : FMath::Clamp(U,-1.1/FlexScale,1.15/FlexScale);
        };
        for (int i=First;i<2;++i)
        {
            const auto& Hand=Hands[i];
            const V Wrist=P.Hands[1]-Racket.RotateVector(Hand.Palm);
            Preferred[i]=Reference(i,Wrist);
            Preferred[i]=FMath::Lerp(Preferred[i],P.Shoulders[i]+P.CapturedUpper[i]*Upper,P.Capture);
            const double Sign=i ? 1. : -1.;
            const V Bias=Side*Sign*3.;
            Outward[i]=V::VectorPlaneProject(Preferred[i]+Bias-P.Hip,Spine).GetSafeNormal();
            V LowerDir=(Wrist-Preferred[i]).GetSafeNormal();
            if (Path.Elbow[i].Valid && P.Capture>.05)
            {
                const auto& E=Path.Elbow[i];
                const auto& W=Path.Wrist[i];
                const V Prior=(W.Last+W.Velocity-E.Last-E.Velocity).GetSafeNormal();
                LowerDir=FMath::Lerp(LowerDir,Prior,P.Capture*.78).GetSafeNormal();
            }
            const Q LastAdjust=Q::MakeFromRotationVector(V(X[3],X[4],X[5])*(.18*(1.-.74*Anchor)));
            const V Local=(LastAdjust*Racket).UnrotateVector(LowerDir);
            const int Index=6+(i-First)*2;
            X[Index]=Clamp(Index,FMath::Atan2(Hand.Curl|Local,Hand.Finger|Local)/FlexScale);
            X[Index+1]=Clamp(Index+1,FMath::Asin(FMath::Clamp(Hand.Across|Local,-1.,1.))/SideScale);
        }
        auto Evaluate=[&](const Variables& A,Errors& E)
        {
            const double Size=1.-Anchor;
            const V Move(A[0]*7.,A[1]*7.,A[2]*7.);
            const V Adjust(A[3]*.18,A[4]*.18,A[5]*.18);
            Rotation=Q::MakeFromRotationVector(Adjust*(1.-.74*Anchor))*Racket;
            Center=P.Hands[1]+Move*Size+(P.Axis-Rotation.GetAxisX())*(Racquet::PalmToCenter*Anchor);
            for (int j=0;j<6;++j) E[j]=A[j];
            if (Path.Elbow[1].Valid)
                for (int j=0;j<6;++j) E[(First ? 28 : 55)+j]=(A[j]-Path.PoseChange[j])*1.75;
            for (int i=First;i<2;++i)
            {
                const int Index=6+(i-First)*2;
                const double Flex=A[Index]*FlexScale, Deviation=A[Index+1]*SideScale;
                auto& C=Arms[i];
                C.Wrist=Center-Rotation.RotateVector(Hands[i].Palm);
                C.Elbow=C.Wrist-Rotation.RotateVector(Hands[i].Direction(Flex,Deviation))*Lower;
                const V Arm=C.Elbow-P.Shoulders[i];
                C.Length=Arm.Size();
                C.UpperDir=Arm.GetSafeNormal();
                C.Shoulder=C.Elbow-C.UpperDir*Upper;
                const int J=6+(i-First)*14;
                const V Travel=(C.Elbow-Preferred[i])/3.6;
                E[J]=Travel.X;
                E[J+1]=Travel.Y;
                E[J+2]=Travel.Z;
                E[J+3]=(C.Length-Upper)/1.4;
                E[J+4]=FMath::Max(0.,FMath::Abs(C.Length-Upper)-3.5)*3;
                E[J+5]=FMath::Max(0.,FMath::Abs(Flex)-.93)*5.;
                E[J+6]=FMath::Max(0.,FMath::Abs(Deviation-.07)-.43)*6.;
                const double Radius=20.2+5.8*FMath::Abs(Outward[i]|Side);
                const double Gap=Radius-((C.Elbow-P.Hip)|Outward[i]);
                const double Surface=FMath::Max(0.,Gap)*P.Capture;
                E[J+7]=FMath::Max(Clearance(C.Elbow)*45.,Surface*1.1);
                E[J+8]=Clearance(FMath::Lerp(C.Elbow,C.Wrist,.42))*45.;
                E[J+9]=Clearance(C.Wrist)*20.;
                E[J+10]=Clearance(FMath::Lerp(C.Shoulder,C.Elbow,.72))*9.;
                const double Span=V::Dist(C.Shoulder,C.Wrist);
                E[J+11]=FMath::Max(0.,Span-56.1)*1.6;
                E[J+12]=FMath::Max(0.,21.5-Span)*.6;
                E[J+13]=FMath::Max(0.,-((C.Elbow-P.Hip)|Side)*(i ? 1. : -1.))*.12;
                const double Bend=FMath::Acos(FMath::Clamp(C.UpperDir|((C.Wrist-C.Elbow)/Lower),-1.,1.));
                const int K=First ? 20 : 39+8*i;
                E[K+6]=P.Capture*(Bend-P.CapturedBend[i])/.14;
                if (Path.Elbow[i].Valid)
                {
                    const auto& Last=Path.Elbow[i];
                    const auto& W=Path.Wrist[i];
                    const auto& F=Path.Flexion[i];
                    const V Elastic=(C.Elbow-Last.Last-Last.Velocity*.83)/1.38;
                    const V Drag=(C.Wrist-W.Last-W.Velocity*.87)/1.56;
                    E[K+7]=(Bend-F.Last.X-F.Velocity.X*.74)/.055;
                    for (int j=0;j<3;++j)
                    {
                        E[K+j]=Elastic[j];
                        E[K+3+j]=Drag[j];
                    }
                }
            }
            if constexpr (First==1)
            {
                const V Pole=P.Shoulders[0]-Spine*19.-Side*7.;
                for (int j=0;j<3;++j)
                    E[34+j]=FMath::Max(0.,10.5-RimClearance(FMath::Lerp(P.Shoulders[0],Pole,j*.5)));
            }
            else
            {
                const auto& L=Arms[0];
                const auto& R=Arms[1];
                const V Butt=Center-Rotation.GetAxisX()*4;
                E[71]=Approach(L.Elbow,L.Wrist,R.Shoulder,P.Chest,16.);
                E[34]=Approach(L.Elbow,L.Wrist,R.Elbow,R.Wrist,10.);
                E[35]=Approach(L.Elbow,L.Wrist,R.Shoulder,R.Elbow,12.);
                E[36]=Approach(R.Elbow,R.Wrist,L.Shoulder,L.Elbow,12.);
                E[37]=Approach(L.Elbow,L.Wrist,Butt,Center,9.);
                E[38]=Approach(L.Wrist,Center+Rotation.GetAxisX()*9.5,R.Elbow,R.Shoulder,10.);
                for (int j=0;j<2;++j)
                {
                    if (Center.Z-P.Hip.Z>=26.) break;
                    const V Tip=Center+Rotation.GetAxisX()*15;
                    const V Throat=Center+Rotation.GetAxisX()*27;
                    const V Aim=Center+Rotation.GetAxisX()*49;
                    const int K=61+5*j;
                    E[K]=Approach(Butt,Tip,UpperLeg[j],Knee[j],17.)*1.25;
                    E[K+1]=Approach(Tip,Throat,UpperLeg[j],Knee[j],12.);
                    E[K+2]=Approach(R.Wrist,Butt,UpperLeg[j],Knee[j],16.);
                    E[K+3]=Approach(L.Wrist,Tip,UpperLeg[j],Knee[j],16.);
                    const double Room=FMath::Min3(RimClearance(Knee[j]),RimClearance(FMath::Lerp(Knee[j],Ankle[j],.19)),
                        RimClearance(FMath::Lerp(Knee[j],UpperLeg[j],.19)));
                    E[K+4]=FMath::Max(Approach(Throat,Aim,Knee[j],Ankle[j],17.),(11.-Room)*1.85);
                }
                if (Support<1.)
                {
                    for (int j=6;j<20;++j) E[j]*=Support;
                    for (int j=34;j<47;++j) E[j]*=Support;
                    for (int j=61;j<72;++j) E[j]*=Support;
                }
            }
        };
        FitType::Solve(X,Evaluate,Clamp,9,.64);
        for (int j=0;j<6;++j) Path.PoseChange[j]=X[j];
    }
};
}

void FitGrippedArms(Pose& P,const DriveMotion& Drive,ArmTrajectory& Path)
{
    Gripped::Swing Fit(P,Drive);
    if (Fit.Support>0.) Fit.Fit<0>(Path);
    else
    {
        Fit.Fit<1>(Path);
        Path.Elbow[0].Valid=Path.Wrist[0].Valid=false;
    }
    const FVector Shift=Fit.Center-P.Hands[1], Turn=Fit.Rotation.GetAxisX()-P.Axis;
    const double Near=1.-FMath::SmoothStep(11.,24.,FVector::Dist(P.Hands[0],P.Hands[1]+P.Axis*18.));
    P.Hands[0]+=FMath::Lerp((Shift+Turn*18.)*Near,Shift+Turn*9.5,P.SupportGrip);
    P.Hands[1]=Fit.Center;
    P.Axis=Fit.Rotation.GetAxisX();
    P.Face=Fit.Rotation.GetAxisZ();
    P.Racket=P.Hands[1]+P.Axis*Racquet::PalmToCenter;
    GuideSupport(P);
    if (Drive.Wing>0 && P.SupportGrip<.001)
    {
        const FVector Reach=P.Hands[0]-P.Shoulders[0];
        const double Excess=FMath::Max(0.,Reach.Size()-59.);
        const double Prepare=FMath::SmoothStep(-49.,-38.,Drive.Frame)*(1.-FMath::SmoothStep(-16.,-9.,Drive.Frame));
        P.Hands[0]-=Reach.GetSafeNormal()*(Prepare*Excess*Excess/(Excess+7.));
    }
    for (int i=Fit.Support>0. ? 0 : 1;i<2;++i)
    {
        const auto& C=Fit.Arms[i];
        Path.Elbow[i].Observe(C.Elbow);
        Path.Wrist[i].Observe(C.Wrist);
        const double Bend=FMath::Acos(FMath::Clamp(C.UpperDir|((C.Wrist-C.Elbow)/Gripped::Lower),-1.,1.));
        Path.Flexion[i].Observe(FVector(Bend,0,0));
        const double Position=i ? 1. : Fit.Support;
        P.Solved[i]=Position>=1.;
        P.Shoulders[i]=FMath::Lerp(P.Shoulders[i],C.Shoulder,Position);
        P.Elbows[i]=FMath::Lerp(P.Elbows[i],C.Elbow,Position);
    }
}
}
