#include "DriveMotion.h"
#include "Athlete.h"

namespace Tennis
{
namespace
{
using V=FVector;
double Ease(double Start,double End,double T) { return FMath::SmoothStep(Start,End,T); }
double Window(double A,double B,double C,double D,double T)
{
    return Ease(A,B,T)*(1-Ease(C,D,T));
}

struct Key { double Frame; V Value; };

V Curve(double T,std::initializer_list<Key> Keys)
{
    const Key* A=Keys.begin();
    const Key* Last=Keys.end()-1;
    if (T<=A->Frame) return A->Value;
    if (T>=Last->Frame) return Last->Value;
    while (T>A[1].Frame) ++A;
    const Key* B=A+1;
    const Key* Prev=A==Keys.begin() ? A : A-1;
    const Key* Next=B==Last ? B : B+1;
    const double Span=B->Frame-A->Frame;
    return FMath::CubicInterp(A->Value,(B->Value-Prev->Value)*(Span/(B->Frame-Prev->Frame)),
        B->Value,(Next->Value-A->Value)*(Span/(Next->Frame-A->Frame)),(T-A->Frame)/Span);
}
}

void DriveMotion::Advance(const Practice& G,const Practice& Other,int Point,bool AllowStep)
{
    if (Feed!=Point)
    {
        *this=DriveMotion{};
        Feed=Point;
        for (int i=0;i<2;++i)
        {
            Shoes[i].Floor=G.Player+V(0,i ? 29 : -29,0);
            Shoes[i].Yaw=i ? 12 : -12;
        }
    }
    LastFrame=Frame;
    const bool Incoming=G.State==Phase::Incoming && G.HitFrame>0;
    const double Since=60*(G.Swing-G.Duration);
    const bool Swing=Since<=48;
    const double Until=(G.HitFrame-G.Frame)*Step*60;
    // A change of side travels back through the common ready pose.
    if (!Swing && Frame>0) Frame=-60;
    if (Swing)
    {
        Wing=G.Side;
        // A mistimed swing can finish at its own pace when there is no contact to meet.
        if (!G.Committed && G.State!=Phase::Outgoing)
            Frame+=FMath::Clamp(Since-Frame,0.,(Frame < -13 || Frame > 10 ? 100 : 64)*Step);
        else Frame=Since;
    }
    else
    {
        if (Frame<=-59.99) Wing=G.Side;
        const double Limit=G.Holding ? -1. : -24.;
        const double Target=Incoming && Wing==G.Side ? FMath::Clamp(-Until,-60.,Limit) : -60.;
        Frame+=FMath::Clamp(Target-Frame,(Incoming ? -132. : -85.)*Step,125*Step);
    }
    const double T=Frame;
    const bool Back=Wing<0;
    if (Incoming || (G.State==Phase::Outgoing && T<2))
        Height+=FMath::Clamp(G.Contact.Z-Height,-260*Step,260*Step);
    const double Low=FMath::Clamp((100-Height)/50,0.,1.);
    const double High=FMath::Clamp((Height-100)/45,0.,1.);
    const double SpeedNow=G.Velocity.Size2D();
    Speed+=.085*(SpeedNow-Speed);
    if (T < -28 || !Back || T>=39) StepThrough=false;
    const bool TimeToPlant=Incoming && (G.Holding || G.Committed) && Until>=21 && Until<=27;
    if (AllowStep && Back && !StepThrough && TimeToPlant && G.Return!=Stroke::Slice &&
        FMath::Abs(G.Contact.Y)<310 && SpeedNow<145 && V::Dist2D(G.Player,G.Setup)<16)
    {
        StepThrough=true;
        Plant=G.Setup;
    }
    const double Run=Ease(65,540,Speed);
    Heading+=.06*(FMath::Clamp(G.Velocity.Y*.11,-60.,60.)*Run-Heading);
    const double Strength=(.54+.46*G.Charge)*(.64+.36*G.Balance);
    if (T<1)
    {
        Power+=.085*(Strength-Power);
        const bool Slicing=G.Return==Stroke::Slice && (G.Assist || G.Holding || Swing);
        Cut+=FMath::Clamp(double(Slicing)-Cut,-Step*4,Step*4);
        Brush+=.08*((G.Return==Stroke::Loop ? 1.35 : G.Return==Stroke::Topspin ? 1. : 0.)-Brush);
    }
    const double Lead=Other.Committed || Other.Holding ? (Other.Frame-Other.HitFrame)*Step*60 : -60;
    const double Read=Incoming ? G.Frame*Step*60 : Lead;
    const double TargetSplit=Window(-6,0,0,5,Read)*(1-Run*.82);
    Split+=FMath::Clamp(TargetSplit-Split,-Step*21,Step*16);
    const double Sink=Window(1,8,10,18,Read);
    const double Load=Window(-37,-10,-8,3,T);
    const double Drive=Window(-3,7,8,17,T);
    const double Finish=Window(6,17,18,42,T);
    const double Set=Window(-46,-14,15,42,T);
    const double Push=Window(17,27,28,39,T);
    const double Ready=1-Window(-60,-31,26,48,T);
    const double Weight=Power*(1-.57*Run);
    const V Body=Curve(T,{{-60,{0,0,0}},{-40,{24,53,14}},{-24,{49,90,19}},
        {-12,{57,97,28}},{-6,{39,74,36}},{0,{-3,23,43}},{5,{-27,-32,36}},
        {12,{-44,-70,10}},{18,{-36,-61,-7}},{25,{-25,-32,-6}},{34,{-16,-14,-3}},{48,{0,0,0}}});
    Gaze=Body.Z;
    Hips=Heading*(1-.72*Set)+Wing*(Body.X+(Back ? 10*Load+9*Window(-9,0,0,8,T) : 0))*(1-.24*Run);
    Turn=Heading*.51*(1-Set)+Wing*(Body.Y+(Back ? 11*Load+13*Window(-11,0,1,9,T) : 0)
        +Finish*(17*(1-Power)+23*Cut));
    const double Crouch=Window(-30,-10,-1,13,T);
    const double Rise=Drive*(3+5*Weight+High-2*Low);
    const double HeightZ=84-8*Run+7*Split-12*Sink-14*Load-10*Finish+Rise+6*Push
        +Crouch*(6*High-10*Low)+Ready*.75*FMath::Sin(G.Time*4);
    const double Travel=Window(-3,15,16,40,T);
    const double Forward=Weight*(26*Travel-9*Load);
    const double Return=Window(8,21,21,37,T);
    const double Across=Weight*(14*Load-16*Return);
    Center=G.Player+V(Forward,Wing*Across,HeightZ);
    if (StepThrough)
    {
        const double Stride=Window(-26,-12,11,38,T);
        const double Shift=Ease(-8,11,T);
        const double Thrust=Window(-8,10,11,29,T);
        Center.X+=Stride*FMath::Lerp(-3.,6.,Shift)+Thrust*3;
        Center.Y+=Stride*FMath::Lerp(-4.,3.,Shift);
        Center.Z+=3*Stride-5*Drive+3*Finish-2*Push-3*Window(4,11,26,36,T);
        Hips-=Stride*(13-10*Shift);
    }
    StepFeet(G);
}

void DriveMotion::StepFeet(const Practice& G)
{
    const double T=Frame;
    const double Run=Ease(80,480,Speed);
    const double Set=Window(-33,-12,-1,13,T)*(1-Run);
    const double Land=Window(-1,11,16,33,T);
    const int Outside=Wing>0;
    const V Travel=G.Velocity.GetClampedToMaxSize(540.);
    auto Target=[&](int i,double Lead)
    {
        const double Sign=i ? 1 : -1;
        const double Stagger=Set*(Wing>0 ? 18 : 23);
        const double Width=30+5*Set-9*Run;
        const V Stance(-Sign*Wing*Stagger,Sign*Width,0);
        const V Follow(16*Land,-Wing*9*Land,0);
        return G.Player+Follow+Stance.RotateAngleAxis(Heading*.45,V::UpVector)+Travel*Lead;
    };
    auto Lift=[&](int i,double Seconds,double Amplitude)
    {
        Shoe& S=Shoes[i];
        S.Start=S.Floor;
        S.StartYaw=S.Yaw;
        S.Progress=0;
        S.Duration=Seconds;
        S.Lift=Amplitude;
    };
    const bool Settled=Speed<130;
    const bool Stride=StepThrough && T<17;
    const bool Strike=T>=-2 && T<17 && Settled;
    if (Stride)
    {
        if (LastFrame < -17 && T>=-17) Lift(1,.184,5);
        if (LastFrame < -1 && T>=-1) Lift(0,.244,7+2*Power);
        if (T < -17 && Shoes[0].Progress>=1 && V::Dist2D(Shoes[0].Floor,Plant+V(-22,-21,0))>8)
            Lift(0,.132,3);
    }
    else if (Strike)
    {
        if (LastFrame<0 && T>=0) Lift(Outside,.193,4+3*Power);
        if (LastFrame<1 && T>=1) Lift(1-Outside,.234,4+4*Power);
    }
    else if (Split<.05)
    {
        const double Seconds=.133+.028*Run;
        const bool Both=Shoes[0].Progress>=1 && Shoes[1].Progress>=1;
        if (Both)
        {
            const double A=V::Dist2D(Shoes[0].Floor,Target(0,.12));
            const double B=V::Dist2D(Shoes[1].Floor,Target(1,.12));
            int Next=B>A;
            if (FMath::Abs(Travel.Y)>90)
            {
                const double Width=Shoes[1].Floor.Y-Shoes[0].Floor.Y;
                Next=Width>67 ? Travel.Y<0 : Travel.Y>0;
            }
            if (T>=17 && T<26 && Speed>35 && Travel.Y*Wing<0) Next=1-Outside;
            if (FMath::Max(A,B)>(Set>.3 ? 9 : 16))
                Lift(Next,T>=17 && T<25 ? .198 : Seconds,T>=17 && T<25 ? 3. : 4+5*Run);
        }
        else for (int i=0;i<2;++i)
        {
            if (Shoes[i].Progress<1) continue;
            const bool Recover=T>=24 && T<29 && i==Outside && Speed>85;
            if (V::Dist2D(Shoes[i].Floor,G.Player)>42 || Recover)
                Lift(i,Seconds,Recover ? 4.5 : 5+7*Run);
        }
    }
    for (int i=0;i<2;++i)
    {
        Shoe& S=Shoes[i];
        const double Sign=i ? 1 : -1;
        if (S.Progress<1)
        {
            S.Progress=FMath::Min(1.,S.Progress+Step/S.Duration);
            const double U=S.Progress;
            const double Blend=Ease(0,1,U);
            const double Lead=S.Duration*(1.21-U);
            const V Aim=Stride ? Plant+(i ? V(33,12,0) : T < -1 ? V(-22,-21,0) : V(38,-23,0)) :
                Strike ? G.Player+V(i==Outside ? 7 : 34,Wing*(i==Outside ? 16 : -43),0) : Target(i,Lead);
            const double Yaw=Stride ? (i ? -28 : T < -1 ? -64 : -6) : Strike ? Wing*(i==Outside ? -4 : -23) :
                Sign*12+.8*Heading+Wing*Set*(i==Outside ? 44 : 34);
            if (U<.04) { S.Goal=Aim; S.GoalYaw=Yaw; }
            else if (U<.83)
            {
                S.Goal+=(Aim-S.Goal).GetClampedToMaxSize((180+Speed)*Step);
                S.GoalYaw+=FMath::Clamp(Yaw-S.GoalYaw,-1.8,1.8);
            }
            S.Floor=FMath::Lerp(S.Start,S.Goal,Blend);
            const double Relative=Sign*(S.Floor.Y-G.Player.Y);
            const double Other=Sign*(Shoes[1-i].Floor.Y-G.Player.Y);
            const double MinWidth=FMath::Max(8.,Other+18)*Ease(90,310,FMath::Abs(Travel.Y));
            if (Travel.Y*Sign<0)
            {
                const double Clearance=Relative-MinWidth;
                const double Offset=Clearance < -9 ? -Clearance : FMath::Square(FMath::Max(0.,9-Clearance))/36;
                S.Floor.Y+=Sign*Offset*Ease(.65,.97,Shoes[1-i].Progress)*Ease(0,.4,U);
            }
            S.Yaw=FMath::Lerp(S.StartYaw,S.GoalYaw,Blend);
            S.Floor.Z+=S.Lift*FMath::Square(FMath::Sin(PI*U));
        }
        const double Toe=StepThrough ? (i ? 16*Window(8,15,18,27,T) :
            38*Window(-8,1,4,13,T)+24*Window(17,25,26,37,T)) :
            i==Outside ? 33*Window(-3,3,4,12,T)+26*Window(17,25,26,37,T) :
            18*Window(-5,4,6,16,T);
        const double Roll=FMath::Max(Toe*(1-Run*.7),Run*24*Window(0,.24,.4,.93,S.Progress));
        S.Heel+=FMath::Clamp(Roll-S.Heel,-Step*480,Step*480);
    }
}

void DriveMotion::Apply(const Practice& G,Pose& P) const
{
    const bool Back=Wing<0;
    const double FollowSpeed=FMath::Lerp(.87,1.08,Power);
    const double T=Frame+(FollowSpeed-1)*Frame*Window(0,3,14,39,Frame);
    const double Low=FMath::Clamp((100-Height)/50,0.,1.);
    const double High=FMath::Clamp((Height-100)/45,0.,1.);
    const double Drop=Window(-20,-6,-4,0,T);
    const double Wrap=Window(3,12,19,36,T);
    const double Strike=Window(-13,-1,1,12,T);
    const double Reach=Window(-12,-1,0,11,T);
    const double Set=Window(-54,-28,22,46,T);
    const double Run=Ease(120,500,Speed);
    const V Nominal(50,Back ? -81 : 99,Height);
    const bool Whiff=G.State==Phase::Incoming && !G.Holding && !G.Committed && G.Swing<G.Duration+.55;
    const V Target=Whiff ? G.Player+Nominal : G.Contact;
    const V Miss=(Target-G.Player-Nominal).GetClampedToMaxSize(62.);
    const V Extension=V(Miss.X,Miss.Y,0)*Reach;
    P.Hip=Center+Extension*.28;
    P.Hips=Hips;
    P.Turn=Turn;
    P.Look=Wing*Gaze;
    P.LookPitch=-4+Window(-19,0,3,15,T)*(-15-13*Low+14*High);
    const double Bend=Window(-29,-6,0,14,T);
    const double Extend=Window(-13,-1,2,11,T)*(1-.45*Run);
    const V Spine(15+4*Run+Bend*(6*Low-5*High)-4*Wrap-Extend*(8+3*Low-2*High),
        Wing*(7*Set+Bend*(5+7*Low-4*High)-(StepThrough ? 16 : 21)*Wrap-Extend*(7+5*Low-2*High)),46-6*Low*Bend);
    const V Lean=(Spine+Extension*.48).GetSafeNormal();
    P.Chest=P.Hip+Lean*48;
    P.Head=P.Chest+Lean*22;
    const V Across=FQuat::FindBetweenNormals(V::UpVector,Lean).RotateVector(FRotator(0,Turn+90,0).Vector());
    for (int i=0;i<2;++i)
    {
        const Shoe& S=Shoes[i];
        const double A=FMath::DegreesToRadians(S.Heel);
        const double Offset=16*(1-FMath::Cos(A))+13.4657*FMath::Sin(A);
        const double Lift=16*FMath::Sin(A)-13.4657*(1-FMath::Cos(A));
        P.Ankles[i]=S.Floor+FRotator(0,S.Yaw,0).Vector()*Offset+V(0,0,8+Lift+6*Split);
        P.Heel[i]=S.Heel;
        P.FootYaw[i]=S.Yaw;
        P.Shoulders[i]=P.Chest+Across*(i ? 20 : -20);
    }

    // The two hands travel together on the backhand. Use the opposite face of the same racket.
    const V Ready(35,2,-18), Vertical(55,2,83), Neutral(17,-98,-9);
    V Grip=Back ? Curve(T,{{-60,Ready},{-47,{28,-13,-14}},{-33,{11,-35,-13}},{-20,{-7,-38,-13}},
        {-12,{-10,-36,-17}},{-7,{-6,-34,-29}},{-4,{5,-36,-37}},{0,{27,-29,-29}},
        {4,{45,-10,-14}},{8,{46,16,4}},{13,{27,34,14}},{18,{9,40,18}},
        {25,{20,34,6}},{34,{37,13,-14}},{46,Ready},{48,Ready}}) :
        Curve(T,{{-60,Ready},{-50,{26,23,-13}},{-39,{1,40,-8}},{-28,{-17,43,0}},
        {-19,{-30,41,2}},{-11,{-42,41,-15}},{-7,{-39,40,-29}},{-4,{-24,42,-38}},
        {0,{21,46,-30}},{3,{43,43,-21}},{6,{54,31,-9}},{9,{56,5,4}},{12,{46,-24,15}},
        {16,{23,-43,16}},{20,{13,-44,11}},{26,{22,-40,1}},{34,{36,-17,-15}},{44,Ready},{48,Ready}});
    V Shaft=Back ? Curve(T,{{-60,Vertical},{-46,{28,-36,86}},{-31,{-61,-42,66}},
        {-19,{-80,-34,53}},{-11,{-92,-34,30}},{-5,{-66,-64,-32}},
        {-3,{-29,-88,-25}},{0,{22,-100,10}},{4,{59,-64,45}},{8,{40,-5,89}},
        {12,{-36,35,87}},{17,{-74,58,42}},{21,{-66,61,28}},
        {28,{-41,36,80}},{36,{34,16,89}},{46,Vertical},{48,Vertical}}) :
        Curve(T,{{-60,Vertical},{-50,{34,23,91}},{-37,{-10,41,91}},{-26,{-16,60,78}},
        {-18,{-15,80,57}},{-12,{-9,98,18}},{-8,{-25,96,-10}},{-5,{-62,68,-37}},
        {-3,{-44,78,-41}},{0,{22,100,10}},{3,{50,82,38}},{6,{62,53,58}},{9,{50,-6,86}},
        {12,{-22,-32,92}},{16,{-93,-17,28}},{20,{-94,-12,-27}},
        {26,{-65,-27,70}},{33,{12,-23,95}},{44,Vertical},{48,Vertical}});
    const double Slot=Window(-24,-6,-3,0,T);
    const double Follow=Window(0,4,7,15,T);
    const double Loop=Brush-1;
    if (!Back) Grip.Y+=Window(-13,-5,-4,0,T)*(7+16*High-5*Low+13*Cut);
    Grip.X+=Slot*((Back ? 11 : 9)*High+10*(1-Power))+Follow*(6*High-4*Low)+Wrap*9*(1-Power);
    Grip.X+=(Back ? 8 : 5)*Window(0,4,5,11,T);
    Grip.Z+=Slot*(11*High-4*Low+18*Cut)*(1-Strike*.85)+Follow*(6*High+5*Low-25*Cut)-Wrap*26*Cut;
    const double SpinLift=Loop*(Loop>0 ? 18 : 7)*(1-Cut);
    Grip.Z+=SpinLift*(Window(1,5,15,29,T)-Window(-16,-6,-4,-1,T));
    Shaft.X+=Drop*(31*High+15*(1-Power))+Follow*11*High;
    Shaft.Z+=Slot*(50*High-16*Low+45*Cut-6*Loop)+Follow*(3*High-5*Low-34*Cut+6*Loop)-Wrap*20*Cut;
    const V Anchor=Back ? V(27,-29,-29) : V(21,46,-30);
    const double Chip=Window(-12,-6,20,38,T)*Cut;
    if (Chip>0)
    {
        Grip=FMath::Lerp(Grip,Curve(T,{{-10,Back ? V(-5,-47,-13) : V(-36,54,-4)},
            {-5,Back ? V(1,-46,-18) : V(-19,54,-12)},{0,Anchor},
            {4,{Back ? 38. : 44.,Wing*21.,-35+10*Low}},{9,{48,-Wing*3.,-30+4*Low}},
            {15,{44,-Wing*13.,-21}},{23,{40,-Wing*19.,-13}}}),Chip);
        Shaft=FMath::Lerp(Shaft,Curve(T,{{-10,{-69,Wing*43.,61}},
            {-5,{-53,Wing*76.,34-30*Low+28*High}},{-3,{-31,Wing*90.,25-13*Low+15*High}},
            {0,{22,Wing*100.,10}},{4,{69,Wing*72.,-11-44*Low+18*High}},
            {8,{82,Wing*51.,-19-50*Low+28*High}},{14,{92,Wing*38.,-8-28*Low+17*High}},
            {22,{89,Wing*33.,26}}}),Chip);
    }
    const V HitAxis=V((Back ? -.10 : .02)+.06*Low-.095*High,Wing,FMath::Clamp((Height-90)/90,-.7,.57)).GetSafeNormal();
    const V MidAxis(.22,Wing,.10);
    P.Axis=(Shaft*.01+(HitAxis-MidAxis)*Window(-8,0,0,9,T)).GetSafeNormal();
    V Strings=Back ? Curve(T,{{-60,Neutral},{-45,{-34,-82,-21}},{-30,{-50,59,-8}},
        {-14,{-49,86,11}},{-7,{-64,70,26}},{-3,{-95,2,25}},{0,{-100,-22,0}},
        {5,{-62,-78,15}},{12,{8,-93,31}},{20,{-8,-94,35}},{31,{11,-98,12}},{48,Neutral}}) :
        Curve(T,{{-60,Neutral},{-51,{46,-88,6}},{-37,{93,-32,24}},{-26,{89,33,8}},
        {-18,{85,47,-10}},{-12,{81,14,-53}},{-8,{61,3,-78}},{-5,{70,36,-59}},
        {-3,{93,25,-33}},{0,{100,-22,0}},{6,{65,-73,-15}},{12,{2,-94,-32}},
        {16,{8,-86,-50}},{21,{22,-88,-43}},{27,{-36,-88,-43}},{35,{-22,-96,-19}},{44,Neutral},{48,Neutral}});
    Strings.Z+=Wing*(Drop*(30*High+65*Cut)+Strike*28*Cut);
    Strings=FMath::Lerp(Strings,V(Wing*54,-87,Wing*42),Window(.1,6,19,39,T)*Cut);
    P.Face=V::VectorPlaneProject(Strings,P.Axis).GetSafeNormal();
    const V Contact=Target-V(BallRadius,0,0)-HitAxis*Racquet::PalmToCenter;
    P.Hands[1]=P.Chest+Grip+((Contact-P.Chest-Anchor).GetClampedToMaxSize(70.))*Strike;
    const V Radius=P.Hands[1]-P.Shoulders[1];
    const double Open=Back ? Window(-11,-4,-3,0,T) : Window(-14,-6,-3,0,T);
    P.Hands[1]+=Radius.GetSafeNormal()*FMath::Max(0.,(Back ? 57 : 63)-Radius.Size())*Open*(1-Cut);
    P.Racket=P.Hands[1]+P.Axis*Racquet::PalmToCenter;
    const V Free=Curve(T,{{-60,{44,-3,-7}},{-48,{29,34,3}},{-37,{27,52,3}},{-23,{24,71,3}},
        {-14,{23,73,4}},{-9,{42,64,4}},{-5,{57,32,0}},{-1,{43,-10,4}},
        {2,{30,-20,4}},{6,{18,-23,0}},{12,{10,-24,-8}},{18,{6,-22,-14}},
        {25,{8,-24,-17}},{30,{9,-30,-20}},{35,{19,-36,-15}},{41,{41,-14,-5}},{48,{44,-3,-7}}});
    const V Throat=P.Hands[1]+P.Axis*18+V(-2,-5,0);
    P.SupportGrip=Back ? Window(-60,-44,26,43,T)*(1-Cut) : 0.;
    const double Release=Cut*Window(-27,-8,16,39,T);
    const V Balance=FMath::Lerp(Throat,P.Chest+V(-4,-53,-15),Release)+V(23,0,5)*(4*Release*(1-Release));
    const V OffHand=Back ? Balance :
        FMath::Lerp(Throat,P.Chest+Free,Window(-48,-32,34,45,T));
    P.Hands[0]=FMath::Lerp(OffHand,P.Hands[1]+P.Axis*9.5,P.SupportGrip);
    P.ArmControl=P.GripFit=1;
    const double GripChange=Window(-59,-40,28,47,T);
    P.GripRoll=FMath::Lerp(74.,Back ? 98. : 54.+5*Cut,GripChange);
    P.GripDiagonal=FMath::Lerp(-27.,Back ? -38. : -23.,GripChange);
    P.FreePalm=Curve(T,{{-60,{-3,7,-6}},{-51,{-8,3,-7}},{-29,{-5,0,-10}},
        {-9,{-2,0,-10}},{-2,{2,7,-5}},{4,{0,10,-1}},{16,{-2,10,-4}},{34,{-2,5,-8}},{48,{-3,7,-6}}});
    const V Left(-10,-26,-38),Right(-21,28,-40);
    const V A=Back ? Curve(T,{{-60,Left},{-35,{-38,-12,-26}},{-12,{-42,3,-24}},
        {0,{-23,-28,-37}},{9,{26,-23,-21}},{17,{42,-8,-9}},{30,{16,-25,-22}},{48,Left}}) :
        Curve(T,{{-60,Left},{-52,{12,-28,-35}},{-38,{32,-9,-21}},{-22,{39,6,-14}},
        {-11,{35,10,-13}},{-4,{27,-27,-12}},{1,{0,-38,-18}},{8,{-21,-28,-34}},
        {19,{-19,-27,-31}},{31,{-20,-23,-39}},{48,Left}});
    const V B=Back ? Curve(T,{{-60,Right},{-36,{6,26,-27}},{-14,{23,12,-17}},
        {-4,{31,14,-15}},{3,{26,19,-22}},{9,{26,17,-16}},{15,{32,2,-6}},{22,{31,-7,-10}},{34,{9,23,-36}},{48,Right}}) :
        Curve(T,{{-60,Right},{-52,{-42,6,-31}},{-38,{-45,-1,-30}},{-22,{-49,-10,-24}},
        {-10,{-42,-10,-2}},{-5,{-40,3,3}},{0,{-34,3,-35}},{5,{1,22,-25}},
        {10,{30,15,-11}},{15,{44,13,-4}},{21,{46,9,-6}},{31,{23,35,-20}},{43,Right},{48,Right}});
    for (int i=0;i<2;++i)
    {
        const V Direction=P.Hands[i]-P.Shoulders[i];
        P.Shoulders[i]+=Direction.GetSafeNormal()*FMath::Clamp(Direction.Size()-(56+10*Extend),0.,8.);
        const V SlicePole=i ? V(10,34,-28) : V(-36,-9,-20);
        P.Elbows[i]=P.Shoulders[i]+FMath::Lerp(i ? B : A,SlicePole,Back ? Release : 0.);
    }
}
}
