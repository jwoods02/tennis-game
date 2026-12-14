#include "SliceMotion.h"
#include "Athlete.h"
#include "DriveMotion.h"

namespace Tennis
{
namespace Slice
{
using V=FVector;
using Q=FQuat;

struct Key { double Time; V Value; };

V Path(double T,std::initializer_list<Key> Keys)
{
    const Key* A=Keys.begin();
    const Key* End=Keys.end()-1;
    if (T<=A->Time) return A->Value;
    if (T>=End->Time) return End->Value;
    while (T>A[1].Time) ++A;
    const Key* B=A+1;
    const Key* Before=A==Keys.begin() ? A : A-1;
    const Key* After=B==End ? B : B+1;
    const double Span=B->Time-A->Time;
    return FMath::CubicInterp(A->Value,(B->Value-Before->Value)*(Span/(B->Time-Before->Time)),
        B->Value,(After->Value-A->Value)*(Span/(After->Time-A->Time)),(T-A->Time)/Span);
}

struct Hold
{
    int Wing;
    double Roll,Diagonal;

    Q Rotation(V Angles) const
    {
        const double Yaw=Wing*(90.-Angles.X);
        const V Shaft=FRotator(Angles.Y,Yaw,0).Vector();
        const V Normal=FRotator(0,Yaw-90,0).Vector();
        return FRotationMatrix::MakeFromXZ(Shaft,Normal.RotateAngleAxis(-Wing*Angles.Z,Shaft)).ToQuat();
    }

    V Palm() const
    {
        const double Tilt=FMath::DegreesToRadians(12.71-Diagonal);
        return V(10.48*FMath::Sin(Tilt)-.65,2.8,10.48*FMath::Cos(Tilt)).RotateAngleAxis(Roll,V::ForwardVector);
    }

    V Strike(V ToBall,V& Angles,double Span) const
    {
        // Fit the shaft to a reachable wrist before animating the arm through contact.
        const V Lever=Palm()+V(Racquet::PalmToCenter,0,0);
        auto Reach=[&](V Key){return ToBall-Rotation(Key).RotateVector(Lever);};
        const V Initial=Angles;
        for (int i=0;i<3;++i)
        {
            const double Distance=Reach(Angles).Size();
            const double Yaw=Reach(Angles+V(1,0,0)).Size()-Distance;
            const double Tilt=Reach(Angles+V(0,1,0)).Size()-Distance;
            const V Gradient(Yaw,Tilt,0);
            const V Shift=Gradient*((Span-Distance)/(.08+Gradient.SizeSquared()));
            Angles=Initial+(Angles+Shift-Initial).GetClampedToMaxSize(18.);
        }
        const V ToWrist=Reach(Angles);
        const FRotator Direction=ToWrist.Rotation();
        return V(FMath::Clamp(Wing*Direction.Yaw,-25.,54.),FMath::Clamp(Direction.Pitch,-69.,30.),
            FMath::Clamp(ToWrist.Size(),32.,59.3));
    }
};
}

void ApplySlice(Pose& P,const DriveMotion& D,const Practice& G)
{
    using namespace Slice;
    const double W=D.Cut*FMath::SmoothStep(-43.,-24.,D.Frame)*(1-FMath::SmoothStep(23.,44.,D.Frame));
    if (W<=0) return;
    const bool Back=D.Wing<0;
    const double Low=FMath::Clamp((100-D.Height)/50,0.,1.);
    const double High=FMath::Clamp((D.Height-100)/45,0.,1.);
    const double Pressure=FMath::Max3(D.Stretch,D.Jam,D.Defend);
    const V Travel=G.Velocity*(FMath::Clamp(D.Frame,-6.,6.)/60.);
    const V Target=D.ContactGoal(G)+Travel;
    double Speed=FMath::Lerp(.85,1.03,D.Power);
    const auto Plan=SwingIntent::Plan(Stroke::Slice,G.Charge,G.Error,G.Balance,Target-G.Player,D.Wing);
    const double Window=1.-FMath::SmoothStep(4.,14.,FMath::Abs(D.Frame));
    const double Rate=Plan.Forward/(Back ? 1080. : 1000.)*(1.-.12*D.Stretch+.08*D.Jam+.1*D.Defend);
    Speed=FMath::Lerp(Speed,FMath::Clamp(Rate,.83,Back ? 1.19 : 1.24),Window);
    const double Drop=FMath::Clamp(-Plan.Lift*(Back ? 1.51 : 1.4),.4,.82);
    const double Drive=FMath::Clamp((Plan.Forward-550.)/680.,.54,1.38)*(Back ? 1. : 1.45);
    const double T=D.Frame*FMath::Lerp(Speed,1.,FMath::SmoothStep(10.,32.,FMath::Abs(D.Frame)));
    const double Late=FMath::SmoothStep(0.,8.,T)*(1-FMath::SmoothStep(18.,32.,T));
    const double Set=FMath::SmoothStep(-22.,-10.,T)*(1-FMath::SmoothStep(1.,18.,T));
    P.Turn+=W*(Back ? -20*Late : -6*Set);
    const double Reach=W*FMath::SmoothStep(-16.,-3.,T)*(1-FMath::SmoothStep(5.,18.,T));
    const double Extension=G.Player.Y-Target.Y;
    const double Wide=Back ? FMath::SmoothStep(96.,138.,Extension)*(1.-FMath::SmoothStep(159.,190.,Extension)) : 0.;
    const V Lean=Back ? V(2.,-5.-5*Low-29*Wide,0) : V(3.,1.+3*Low,0);
    const V Follow=Back ? V(2,-7,0)*(W*Late) : V::ZeroVector;
    const V Spine=(P.Chest-P.Hip+Lean*Reach+Follow).GetSafeNormal();
    P.Chest=P.Hip+Spine*48;
    P.Head=P.Chest+Spine*22;
    P.LookPitch-=Reach*(3+4*Low);
    if (Back) P.Look-=W*Late*8;
    const Q Tilt=Q::FindBetweenNormals(V::UpVector,Spine);
    const V Across=Tilt.RotateVector(FRotator(0,P.Turn+90,0).Vector());
    for (int i=0;i<2;++i)
        P.Shoulders[i]=FMath::Lerp(P.Shoulders[i],P.Chest+Across*(i ? 20. : -20.),W);

    const Hold Grip{D.Wing,Back ? 164. : 43.,Back ? -17. : -23.};
    // Fit from the expected shoulder at impact so the approach and recovery carry the swing.
    const V StrikeAcross=Tilt.RotateVector(FRotator(0,Back ? 27 : 130,0).Vector());
    const V Origin=FMath::Lerp(P.Shoulders[1],P.Chest+StrikeAcross*20,FMath::SmoothStep(0.,2.,FMath::Abs(T)));
    const V Goal=(Target-Origin-V(BallRadius,0,0)).GetClampedToMaxSize(108.);
    V Strike(Back ? -19. : 4.,5.-26*Low+20*High,11.+6*Low-2*High);
    const V Open=Grip.Strike(Goal,Strike,(Back ? 57.8 : 56.8)-7*D.Jam-2*D.Defend);

    // Shoulder-to-wrist yaw, pitch and span in cm.
    const double Width=14*D.Stretch-10*D.Jam;
    const V Arm=Path(T,{{-41,{48,-21,36}},{-28,{Back ? 116. : 126.,-14,39}},
        {-16,{Back ? 106. : 119.,Back ? 24. : 4.,39}},{-9,{(Back ? 91.-4*Low : 93.)+Width*.5,Back ? 15. : 2.,42}},
        {-5,{(Back ? 68.-9*Low : 62.)+Width,(Back ? 2 : -10)-12*Low+12*High,47}},{-2,Open+V(20,12*Drop,-4)},
        {0,Open},{2,Open+V(-20,-7*Drop,-.8)},{5,{-22+Width,-30-8*Low+13*High,54}},
        {10,{(Back ? -56. : -48.)+Width*.5,-14-9*Low+7*High,54}},{17,Back ? V(-82,14-12*Pressure,56) : V(-61,-12,46)},
        {24,Back ? V(-68,4,53) : V(-55,-14,43)},{35,{-26,-28,42}},{46,{-7,-30,37}}});
    // Shaft sweep from lateral, elevation and face opening in degrees.
    const V Sweep=Path(T,{{-42,{-16,57,14}},{-30,{Back ? -92. : -59.,48,Back ? 13. : 25.}},
        {-15,{Back ? -119. : -78.,40,Back ? 14. : 34.}},{-8,{Back ? -106. : -71.,38-8*Low+8*High,Back ? 11. : 26.}},
        {-4,Strike+V((Back ? -64. : -53.)-6*Drive,13+16*Drop,Back ? 3 : 11)},
        {-2,Strike+V((Back ? -36. : -29.)-5*Drive,(Back ? 19 : 17)*Drop,Back ? 1 : 3)},
        {0,Strike},{2,Strike+V((Back ? 36. : 29.)+5*Drive,(Back ? -19 : -17)*Drop,Back ? 1 : 4)},
        {5,{(Back ? 43. : 62.)+5*Drive,-18-15*Drop-20*Low+16*High,Back ? 21. : 24.}},
        {10,Back ? V(79,-39,38) : V(106,-17,37)},
        {18,Back ? V(128,-10,58) : V(128,11,43)},{25,Back ? V(129,7,49) : V(135,2,43)},
        {34,{111,34,21}},{44,{90,55,9}}});
    const Q R=Grip.Rotation(Sweep);
    const V Wrist=P.Shoulders[1]+FRotator(Arm.Y,D.Wing*Arm.X,0).Vector()*Arm.Z;
    const V Handle=Wrist+R.RotateVector(Grip.Palm());
    const Q Prior=FRotationMatrix::MakeFromXZ(P.Axis,P.Face).ToQuat();
    const Q Frame=Q::Slerp(Prior,R,W);
    P.Axis=Frame.GetAxisX();
    P.Face=Frame.GetAxisZ();
    const V Correction=Target-V(BallRadius,0,0)-Handle-R.GetAxisX()*Racquet::PalmToCenter;
    const double Fit=Wide*(1.-FMath::SmoothStep(.45,6.,FMath::Abs(T)));
    P.Hands[1]=FMath::Lerp(P.Hands[1],Handle+Correction*Fit,W);
    P.GripRoll=FMath::Lerp(P.GripRoll,Grip.Roll,W);
    P.GripDiagonal=FMath::Lerp(P.GripDiagonal,Grip.Diagonal,W);
    P.Racket=P.Hands[1]+P.Axis*Racquet::PalmToCenter;

    const double Release=FMath::SmoothStep(-12.,-5.,T);
    const V Throat=Handle+R.GetAxisX()*15+V(-2,-6,-1);
    const V Counter=Back ? Path(T,{{-12,{12,-43,5}},{-6,{12,-34,-14}},{-3,{6,-36,-16}},{0,{-10,-47,-16}},
        {7,{-40,-47,-14}},{14,{-49,-37,-14}},{21,{-30,-34,-27}},
        {27,{14,-29,-42}},{32,{40,-13,-36}},{38,{36,2,-14}},{43,{36,13,-2}}}) :
        Path(T,{{-40,{19,42,-1}},{-23,{14,60,-3}},{-15,{30,53,0}},{-9,{48,17,0}},
        {-3,{45,-24,-3}},{2,{29,-36,-9}},{8,{22,-32,-16}},{15,{20,-24,-27}},
        {22,{22,-17,-32}},{30,{31,-17,-28}},{37,{36,-11,-13}},{43,{36,13,-2}}});
    const V Balance=FMath::Lerp(Throat,P.Shoulders[0]+Counter,Back ? Release : 1.);
    P.Hands[0]=FMath::Lerp(P.Hands[0],Balance,W);
    P.SupportGrip*=1-W;
    P.FreePalm=FMath::Lerp(P.FreePalm.GetSafeNormal(),V(.3,.35,-.9),W);
    const V Right=Back ? V(30-44*Late,24,-21+6*Late) : V(-36+59*Late,18,-25+9*Late);
    const V Left=Back ? Path(T,{{18,{-35,8,-16}},{24,{-27,-10,-33}},
        {30,{5,-22,-41}},{36,{17,-16,-28}},{41,{16,-15,-24}}}) :
        Path(T,{{-11,{20,-40,-23}},{1,{10,-29,-31}},{8,{-2,-20,-36}},{16,{-6,-13,-39}},
            {24,{-5,-11,-37}},{32,{9,-15,-35}},{41,{15,-12,-24}}});
    P.Elbows[0]=FMath::Lerp(P.Elbows[0],P.Shoulders[0]+Left,W);
    P.Elbows[1]=FMath::Lerp(P.Elbows[1],P.Shoulders[1]+Right,W);
}
}
