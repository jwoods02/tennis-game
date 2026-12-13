#include "CourtSteps.h"
#include "DriveMotion.h"
#include "Athlete.h"

namespace Tennis
{
namespace
{
using V=FVector;

double Ramp(double From,double To,double T)
{
    return FMath::SmoothStep(From,To,T);
}

double Pulse(double Start,double Peak,double End,double T)
{
    return Ramp(Start,Peak,T)*(1-Ramp(Peak,End,T));
}

struct Placement
{
    V Position;
    double Yaw;
};

V Forward(double Yaw)
{
    return FRotator(0,Yaw,0).Vector();
}

V SocketOffset(int Leg,double Yaw)
{
    return V(.52,Leg ? 9 : -9,-1.45).RotateAngleAxis(Yaw,V::UpVector);
}

V Ankle(const DriveMotion::Shoe& S)
{
    const double A=FMath::DegreesToRadians(S.Heel);
    const double Ahead=16*(1-FMath::Cos(A))+13.4657*FMath::Sin(A);
    const double Height=16*FMath::Sin(A)+13.4657*FMath::Cos(A);
    return S.Floor+Forward(S.Yaw)*Ahead+V(0,0,Height);
}
}

void CourtSteps::Advance(DriveMotion& D,const Practice& G,double Read)
{
    const double T=D.Frame;
    const int Outside=D.Wing>0, Inside=1-Outside;
    const double Wing=D.Wing;
    const auto& Travel=G.Velocity;
    const double Speed=Travel.Size2D(), Run=Ramp(150,520,Speed);
    const V ChangeOfPace=((Travel-LastTravel)/Step).GetClampedToMaxSize(2350.);
    LastTravel=Travel;
    const V Intent=D.Footage ? FMath::Lerp(G.Effort,ChangeOfPace,.73) : G.Effort;
    const bool Trouble=FMath::Max3(D.Stretch,D.Jam,D.Defend)>.25;
    const bool Arriving=D.ReadContact && T>=-28 && T<17;
    const bool Brace=Trouble && Arriving;
    const bool Carry=D.RunOut || (D.Stretch>.4 && Wing*Travel.Y>110);
    const bool Stride=D.StepThrough && T>=-27 && T<17;
    if (D.LastFrame < -17 && T>=-17)
        D.SlicePlant=D.ReadContact && D.Cut>.65 && V::Dist2D(G.Player,D.Landing)<65;
    const bool Carve=Arriving && D.SlicePlant && D.Cut>.65 && !Trouble;
    auto& Shoes=D.Shoes;
    if (!Ready)
    {
        Pelvis=D.Center;
        Velocity=Travel;
        Yaw=D.Hips;
        Legs[0].KneeYaw=-12;
        Legs[1].KneeYaw=12;
        LastRead=Read;
        Ready=true;
    }
    if (T < -29 || T>=38) Braced=Gathered=Released=false;
    const bool Both=Shoes[0].Progress>=1 && Shoes[1].Progress>=1;
    const bool RunningSplit=D.Footage && Speed<175;
    const bool PreSplit=(D.Footage ? Read>=-11 && Read < -2.5 && Speed<158 :
        Read>=-8 && Read < -3 && Speed<95) && Both;
    const bool Window=D.Footage ? Read>=-2.5 && Read<=4.25 && RunningSplit :
        LastRead < -3 && Read>=-3 && Read<1 && Speed<95;
    if (Window && SplitTime>.4 && Both)
        SplitTime=0;
    LastRead=Read;
    const bool Hopping=SplitTime<.125;
    D.Split=Hopping ? FMath::Sin(PI*SplitTime/.125) : 0.;

    auto Raise=[&](int i,Placement Goal,double Seconds,double Height,bool Tracking=false)
    {
        auto& S=Shoes[i];
        S.Start=S.Floor;
        S.StartYaw=S.Yaw;
        S.Goal=Goal.Position;
        S.GoalYaw=Goal.Yaw;
        S.Duration=Seconds;
        S.Lift=Height;
        S.Progress=0;
        auto& L=Legs[i];
        L.Motion={};
        L.Face=S.Yaw;
        L.Turning=0;
        L.PathSpeed=V::ZeroVector;
        L.Placed=L.Previous=S.Floor;
        L.Path=S.Floor;
        L.Along=0;
        if (D.Footage && !Hopping)
        {
            const V EndSpeed=(Travel+(Intent*Seconds).GetClampedToMaxSize(215.)).GetClampedToMaxSize2D(G.RunCap);
            const V Arrival=G.Player+(Travel+EndSpeed)*(.5*Seconds);
            const double Span=V::Dist2D(S.Start,S.Goal);
            const double Heading=FMath::Lerp(Yaw,D.Hips,.75);
            L.Motion=D.Footage->Match({S.Start,S.Goal,Pelvis,Arrival,Travel,EndSpeed,S.Yaw,Goal.Yaw,
                Yaw,Heading,Seconds,L.TimeDown,i});
            if (L.Motion && Tracking)
            {
                const double Long=Ramp(72,205,Span);
                const double Clock=FMath::Clamp(double(L.Motion.Seconds),.135,.325);
                const double Tempo=FMath::Lerp(.204,.287,Long);
                S.Duration=FMath::Lerp(Tempo,Clock,.48);
                const auto& Opposite=Shoes[1-i];
                const double Wait=(1.-Opposite.Progress)*Opposite.Duration;
                const V Normal=Travel.GetSafeNormal2D();
                const double Along=((Wait>0 ? Opposite.Goal : Opposite.Floor)-Pelvis)|Normal;
                const double SupportSpeed=FMath::Clamp(Speed+(Intent|Normal)*.085,90.,G.RunCap);
                const double Secure=FMath::Max(.04,(47+Along)/SupportSpeed-Wait);
                const double Flight=.052+.064*Ramp(135,480,SupportSpeed);
                S.Duration=FMath::Min(S.Duration,FMath::Max(.167,Wait+Secure+Flight));
                if (D.Frame>=-31 && D.Frame<11)
                    S.Duration=FMath::Min(S.Duration,.17+.031*Run);
            }
        }
        if (D.Footage) S.Duration=Step*FMath::RoundToInt(S.Duration/Step);
        Legs[i].Tracking=Tracking;
        Legs[i].Avoidance=V::ZeroVector;
        Legs[i].ToeOff=S.Heel;
        LastStep=i;
    };
    const double Lateral=FMath::Abs(Travel.Y);
    const double Projected=FMath::Abs(Travel.Y+FMath::Clamp(Intent.Y*.145,-225.,225.));
    const double TravelSide=FMath::Sign(Travel.Y);
    const bool ToBall=G.State==Phase::Incoming && G.Frame*Step>.15;
    const bool HasTarget=!G.Destination.IsNearlyZero() || ToBall;
    const V Course=G.Destination.IsNearlyZero() ? G.Setup-G.Player : G.Destination-G.Player;
    const double DistanceAhead=HasTarget ? TravelSide*Course.Y : .44*Projected;
    const double LongRun=Ramp(150,259,DistanceAhead);
    const double Accelerate=Ramp(48,205,Lateral)*Ramp(132,338,Projected);
    const double Chase=FMath::Max(LongRun*Accelerate,Ramp(302,560,Lateral)*Ramp(94,197,DistanceAhead));
    const double Sustain=Ramp(132,320,Lateral)*Ramp(32,126,DistanceAhead);
    const double FacingTarget=FMath::Max3(Chase,Sustain*FMath::Max(0.,ChaseTurn*TravelSide),Ramp(257,423,Lateral));
    ChaseTurn+=FMath::Clamp(TravelSide*FacingTarget-ChaseTurn,-Step*7.5,Step*7.5);
    const double FacingRun=FMath::Abs(ChaseTurn);
    const double Unfold=Accelerate*(.35+.65*LongRun);
    const double Load=Ramp(-41,-14,T)*(1.-Ramp(14,31,T));
    const double Face=FMath::Clamp(D.Heading,-58.,58.);
    const double Heading=D.Footage ? FMath::Lerp(Face*.42+TravelSide*Unfold*11.,TravelSide*66.,FacingRun) : Face;
    const double Classic=Ramp(300,515,FMath::Min(Speed,D.Speed+22))*(1-Ramp(190,330,-Travel.X));
    const double Sprint=D.Footage ? FacingRun*(1.-Ramp(190,330,-Travel.X)) : Classic;
    const double LaneYaw=FMath::Lerp(.65*Heading,FMath::Clamp(Travel.Y*.22,-88.,88.),Sprint);
    if (D.Footage)
    {
        const double Early=FMath::Lerp(Heading,ChaseTurn*72.,FacingRun);
        D.Hips=FMath::Lerp(D.Hips,Early,(1.-Load)*.83);
        D.Turn=FMath::Lerp(D.Turn,Early*.59,(1.-Load)*.73);
    }
    const V Base=Stride ? D.Plant : D.Landing;
    auto Walk=[&](int i,double Remaining)
    {
        const double Sign=i ? 1. : -1.;
        const double Leading=Ramp(-120,120,Sign*Travel.Y);
        const double Lead=Remaining+FMath::Lerp(.008+.047*Leading,.055,Sprint);
        V Prediction=Travel*Lead+(Intent*(.33*Lead*Lead)).GetClampedToMaxSize(14.);
        double Lane=LaneYaw;
        if (D.Footage)
        {
            const double After=DistanceAhead-TravelSide*Prediction.Y;
            const double Check=HasTarget ? 1.-Ramp(0,112,After) : Ramp(700,1500,-TravelSide*G.Effort.Y);
            const double Set=ToBall ? Ramp(-45,-26,T+Remaining*60.) : 0.;
            const double TowardNet=Check*(1.-Set*.72);
            Lane=FMath::Lerp(LaneYaw,Heading*.32,TowardNet);
            if (HasTarget && DistanceAhead>=0)
            {
                const double Over=FMath::Max(0.,TravelSide*Prediction.Y-DistanceAhead);
                Prediction.Y-=TravelSide*Over*Check;
            }
        }
        const double Width=FMath::Lerp(30.,19.,Sprint);
        const double Facing=Lane;
        const V Stance=V(0,Sign*Width,0).RotateAngleAxis(Facing,V::UpVector);
        const V Offset=Pelvis-G.Player;
        V Target=G.Player+Prediction+Stance+V(Offset.X,Offset.Y,0)*.45;
        const double Open=D.Footage ? 17*Unfold*Leading*(1.-Sprint) : 0.;
        const double TravelYaw=FMath::Lerp(Heading,Facing,.52+.32*Run)+Sign*(14-8*Run+Open);
        if (Arriving && !Brace && T<0 && Speed<510)
        {
            const double Brake=Ramp(-28,-17,T+60*Remaining)*(1-Ramp(25,61,V::Dist2D(Target,Base)))*(1-Ramp(360,510,Speed));
            const V Plant=i==Outside ? V(-18,Wing*35,0) : V(20,-Wing*24,0);
            Target=FMath::Lerp(Target,Base+Plant,Brake);
        }
        const double Turn=FMath::FindDeltaAngleDegrees(TravelYaw,D.Hips);
        const double PlantTurn=Ramp(-33,-17,T)*(1-Ramp(-12,0,T));
        const double YawGoal=TravelYaw+FMath::Clamp(Turn,-32.,32.)*Ramp(42,82,FMath::Abs(Turn))*PlantTurn;
        return Placement{Target,YawGoal};
    };
    const bool Prepare=Arriving && !Brace && Speed<165 && V::Dist2D(G.Player,Base)<37 && T<0;
    auto Stance=[&](int i)
    {
        const bool Back=i==Outside;
        if (Carve)
            return Placement{Base+(Back ? V(-14,Wing*34,0) : V(30,-Wing*21,0)),Wing*(Back ? 55 : 21)};
        const V Offset=Stride ? (Back ? V(-20,-23,0) : V(32,12,0)) :
            (Back ? V(-21,Wing*36,0) : V(19,-Wing*26,0));
        const double Angle=Stride ? (Back ? -66. : -26.) : Wing*(Back ? 59 : 21);
        const double Weight=D.Stance.Plant*(Stride ? 1. : .61);
        return Placement{Base+FMath::Lerp(Offset,D.Stance.Feet[i],Weight),
            FMath::Lerp(Angle,D.Stance.Yaw[i],Weight)};
    };
    auto Catch=[&](int i)
    {
        const bool Back=i==Outside;
        const V Stretch=Back ? V(1,Wing*34,0) : V(16,Wing*(D.RunOut ? 31 : 14),0);
        const V Jam=Back ? V(-17,Wing*22,0) : V(9,-Wing*37,0);
        const V Retreat=Back ? V(-21,Wing*29,0) : V(12,-Wing*22,0);
        const V Position=D.Stretch>=.4 ? Stretch : D.Jam>D.Defend ? Jam : Retreat;
        const double Until=FMath::Clamp(-T/60.,0.,.28);
        const V Expected=G.Player+Travel*Until;
        const V Plant=Expected+(Base-Expected).GetClampedToMaxSize(18+Until*Until*1000);
        V Goal=Plant+Position;
        if (!Back && D.Stretch>.4)
        {
            const double Outward=Wing*Travel.Y;
            const double Lead=Outward*.16+.7*Wing*(Pelvis.Y-G.Player.Y);
            const double Late=Ramp(-10,-3,T)*Ramp(140,310,Outward);
            Goal.Y+=Wing*FMath::Max(0.,Lead-Wing*(Goal.Y-G.Player.Y))*Late;
        }
        return Placement{Goal,Wing*(Back ? 38+11*D.Stretch : -12)};
    };
    const double Exit=FMath::Clamp(Wing*(.65*(Pelvis.Y-G.Player.Y)+.115*Travel.Y)+21,48.,96.);
    const bool Hold=Arriving && T>=-13 && !Brace && (Speed<165 || Stride || Carve);
    if (SplitTime==0)
    {
        for (int i=0;i<2;++i)
        {
            const double Sign=i ? 1. : -1.;
            const double Width=D.Footage ? 35. : 31.;
            Raise(i,{G.Player+Travel*.125+V(0,Sign*Width,0),Sign*14},.125,3.5);
        }
        Velocity.Z=981*.125*.5;
    }
    else if (!Hopping && !PreSplit)
    {
        if (Brace && T>=-16 && !Braced && Shoes[Outside].Progress>=1 && Shoes[Inside].Progress>.65)
        {
            const Placement Foot=Catch(Outside);
            const double Length=V::Dist2D(Foot.Position,Shoes[Outside].Floor);
            if (Length>21 || (T < -8 && Length>9))
            {
                const double Duration=FMath::Max((-6-T)/60.,Length/900.);
                Raise(Outside,Foot,FMath::Clamp(Duration,.105,.158+.03*Ramp(130,180,Length)),4+3*Run);
            }
            Braced=true;
        }
        else if (Brace && Braced && !Gathered && Both && T<4)
        {
            const V Offset=Pelvis-Ankle(Shoes[Outside]);
            if (Offset.Size2D()>48 && (Offset|Velocity.GetSafeNormal2D())>20) Released=true;
            else Raise(Inside,Catch(Inside),.17-.014*Ramp(390,520,Wing*Travel.Y),5.5);
            Gathered=true;
        }
        else if (Brace && Gathered && !Released && Both && (Carry || D.Jam>.4 || D.Defend>.4)
            && T>=(Carry ? 4*(1-Ramp(210,380,Wing*Travel.Y)) : D.Jam>.4 ? 8 : 12))
        {
            const Placement Goal=Carry ? Placement{G.Player+V(4,Wing*Exit,0),Wing*34} :
                Placement{Base+V(D.Jam>.4 ? 9 : -10,Wing*26,0),Wing*16};
            const double Running=Carry ? Ramp(255,420,Wing*Travel.Y) : 0.;
            const double Length=V::Dist2D(Shoes[Outside].Floor,Goal.Position);
            Raise(Outside,Goal,FMath::Clamp(Length/745.,.147-.033*Running,.147),4);
            Released=true;
        }
        else if (Both && Prepare && T < -1)
        {
            const bool Front=Stride || Carve;
            auto Error=[&](int i)
            {
                const auto Goal=Stance(i);
                return V::Dist2D(Shoes[i].Floor,Goal.Position)+.17*FMath::Abs(Goal.Yaw-Shoes[i].Yaw);
            };
            if (Front && T>=-18 && T < -4 && Error(Inside)>5)
                Raise(Inside,Stance(Inside),Stride ? .145 : .18,5.);
            else if (T < -11 && Error(Outside)>8)
                Raise(Outside,Stance(Outside),Front ? .121 : .153,4.);
            else if (!Front && Error(Inside)>11 && (T < -10 || Wing*(Shoes[Inside].Floor.Y-Base.Y)>-4))
                Raise(Inside,Stance(Inside),.148,3.8);
        }
        else if (Hold && Both && !Released && T>=(Stride ? -1 : Carve ? 4 : 0))
        {
            const V Follow=Stride ? V(35,-28,0) : V(5,Wing*37,0);
            const double Width=Wing*(Shoes[Outside].Floor.Y-Shoes[Inside].Floor.Y);
            if (Stride || D.Cut<.55 || Width<35)
                Raise(Outside,{Base+Follow,Wing*(Carve ? 19 : 10)},Stride ? .255 : .178,Stride ? 11. : 4.6);
            Released=true;
        }
        else if (!Prepare && !Hold && !(Brace && (T>=-18 || Braced)))
        {
            const double Duration=D.Footage ? .202+.08*Run : .15-.022*Run+.04*Sprint;
            int Next=1;
            if (Both)
            {
                const double A=V::Dist2D(Walk(0,Duration).Position,Shoes[0].Floor);
                const double B=V::Dist2D(Walk(1,Duration).Position,Shoes[1].Floor);
                Next=int(B>A);
                const V Launch=Travel+Intent*.08;
                const bool Open=D.Footage && Speed<183 && FMath::Abs(Launch.Y)>58 &&
                    FMath::Abs(Launch.Y)>FMath::Abs(Launch.X)*.54 && (Travel|Intent)>0.;
                if (Open && FMath::Sign(Launch.Y)*(Shoes[Launch.Y>0].Floor.Y-Pelvis.Y)<43.)
                    Next=int(Launch.Y>0);
                else if (LastStep>=0 && Speed>95 && Legs[LastStep].TimeDown<.089)
                    Next=1-LastStep;
                else if (FMath::Abs(Travel.Y)>35 && Speed<330 && Shoes[1].Floor.Y-Shoes[0].Floor.Y<70)
                    Next=int(Travel.Y>0);
                if (T>=16 && T<24 && Wing*Travel.Y < 20 && Wing*(Shoes[Inside].Floor.Y-Pelvis.Y)>-24) Next=Inside;
                const double Distance=Next ? B : A;
                if (Distance>(D.Footage ? 21 : 18) && Legs[Next].TimeDown>.05)
                    Raise(Next,Walk(Next,Duration),Duration,3.5+6.5*Run,true);
            }
        }
        for (int i=0;i<2;++i)
        {
            const V Delta=Pelvis-Shoes[i].Floor;
            const double Rear=Delta|Velocity.GetSafeNormal2D();
            const double Backpedal=Ramp(145,265,-Velocity.X);
            const double Support=(D.Footage ? .071-.025*Run : .03)-.014*FMath::Max(Backpedal,Ramp(35,47,Rear));
            const auto& SwingLeg=Shoes[1-i];
            const bool Passing=(T < -28 || T>=20) && FMath::Abs(Travel.Y)>285 && i==int(Travel.Y>0) &&
                SwingLeg.Progress>=.60 && SwingLeg.Progress<1 && Legs[1-i].Tracking && ((SwingLeg.Goal-Pelvis)|Travel)<0;
            if (Shoes[i].Progress<1 || (Legs[i].TimeDown<Support && (!D.Footage || Rear<33.)) || Rear<(Passing ? -2 : 8) || Velocity.Size2D()<65) continue;
            if (Brace && !Braced && i==Outside && T>=-18 && T < -16) continue;
            if (Brace && Braced && i==Outside && T<15 && Rear<(T>=11 && Carry ? 16 : 31)) continue;
            const V Socket=V(0,i ? 9 : -9,0).RotateAngleAxis(Yaw,V::UpVector);
            const double Reach=(Delta+Socket+Velocity*.021).Size2D();
            const bool RunThrough=T>=11 && T<28 && i==Outside && Wing*Travel.Y>155;
            if (!Passing && (Reach<(RunThrough ? 22 : 46) || (Reach<51 && SwingLeg.Progress<.5))) continue;
            if (Arriving && T>=0 && T<11 && Shoes[1-i].Progress<1 && Reach<64) continue;
            const bool Urgent=D.Footage && (!Arriving || T < -9) && Reach>47 && Rear>29;
            if (Shoes[1-i].Progress<(Urgent ? .12 : (!Arriving || T < -8) && Reach>49 ? .16-.06*Backpedal : .45)) continue;
            if (Brace && i==Outside && Braced && !Released)
            {
                const V Goal=G.Player+V(1,Wing*Exit,0);
                const double Length=V::Dist2D(Shoes[i].Floor,Goal);
                Raise(i,{Goal,Wing*35},FMath::Clamp(Length/570.,.145,.20),4.5);
                Released=true;
            }
            else if (Brace && i==Inside && Braced && !Gathered)
            {
                Raise(i,Catch(i),.173,6);
                Gathered=true;
            }
            else
            {
                const double Duration=D.Footage ? .201+.08*Run : .145+.023*Run;
                Raise(i,Walk(i,Duration),Duration,4+7*Run,true);
            }
        }
    }
    const bool Moving[]={Shoes[0].Progress<1,Shoes[1].Progress<1};
    for (int i=0;i<2;++i)
    {
        auto& S=Shoes[i];
        auto& L=Legs[i];
        const bool OutsideLeg=i==Outside;
        double Roll=0;
        if (S.Progress<1)
        {
            S.Progress=FMath::Min(1.,S.Progress+Step/S.Duration);
            if ((1.-S.Progress)*S.Duration<Step*.5) S.Progress=1.;
            const double U=S.Progress;
            if (L.Tracking && U<.8)
            {
                const auto Aim=Walk(i,(1-U)*S.Duration);
                S.Goal+=(Aim.Position-S.Goal).GetClampedToMaxSize(Step*(245+Speed)*(1-Ramp(.42,.74,U)));
                S.GoalYaw+=FMath::Clamp(Aim.Yaw-S.GoalYaw,-1.45,1.45)*(1-Ramp(.43,.8,U));
            }
            const double Lunge=L.Tracking ? 0. : Ramp(145,200,V::Dist2D(S.Start,S.Goal));
            const double Blend=Ramp(0,1,U)+1.4*Lunge*FMath::Square(U*(1-U))*(1-2*U);
            L.Now=L.Motion.Sample(U);
            const double Freedom=L.Tracking ? 1. : .44;
            const double Scale=Ramp(8,50,V::Dist2D(S.Start,S.Goal));
            const double Weight=L.Motion ? Freedom*Scale : 0.;
            const double Gate=Ramp(0,.29,U)*(1-Ramp(.71,1,U));
            const double Phase=FMath::Lerp(Blend,double(L.Now.Progress),Weight*Gate*.48);
            if (D.Footage && L.Tracking)
            {
                const double Fraction=FMath::Clamp((Phase-L.Along)/FMath::Max(1.e-8,1.-L.Along),0.,1.);
                L.Path=FMath::Lerp(L.Path,S.Goal,Fraction);
                L.Along=FMath::Max(Phase,L.Along);
                S.Floor=L.Path;
            }
            else S.Floor=FMath::Lerp(S.Start,S.Goal,Phase);
            const V Away=V::UpVector^(S.Goal-S.Start).GetSafeNormal2D();
            S.Floor+=Away*FMath::Clamp(double(L.Now.Sway),-9.,9.)*(Weight*Gate*.51);
            const double Desired=FMath::Clamp(double(L.Now.Lift),1.,17.);
            const double Arc=S.Lift*FMath::Square(FMath::Sin(PI*U));
            S.Floor.Z+=FMath::Lerp(Arc,Desired,Weight*Gate*.76);
            const double TurnLimit=525*S.Duration;
            S.Yaw=S.StartYaw+Blend*FMath::Clamp(S.GoalYaw-S.StartYaw,-TurnLimit,TurnLimit);
            const double Point=Hopping ? 7 : Stride && Released && OutsideLeg ? 21 : 8+15*Run;
            Roll=FMath::Lerp(L.ToeOff,Point,Ramp(0,.32,U))*(1-Ramp(.35,.98,U));
            if (L.Motion)
            {
                const double Toe=FMath::Clamp(double(L.Now.Roll),0.,51.);
                const double GateRoll=Ramp(0,.21,U)*(1-Ramp(.56,.95,U));
                Roll=FMath::Lerp(Roll,Toe,Weight*GateRoll*.9);
                const double AngleOffset=FMath::Clamp(L.Now.Facing-S.Yaw,-15.,15.);
                S.Yaw+=AngleOffset*Gate*Weight*.22;
            }
            L.TimeDown=0;
        }
        else
        {
            L.TimeDown+=Step;
            const V Lever=G.Player-S.Floor;
            const double Trailing=Lever|Travel.GetSafeNormal2D();
            Roll=D.Footage ? Ramp(1,45,Trailing)*Ramp(50,245,Speed)*40 :
                Ramp(16,47,Trailing)*Ramp(55,240,Speed)*27;
            if (Arriving && !Released && OutsideLeg && !Brace)
                Roll=FMath::Max(Roll,(Stride ? 34. : 23.)*Ramp(-8,1,T));
            if (T>12 && T<32 && OutsideLeg && !D.StepThrough && Wing*Travel.Y<=0)
                Roll=FMath::Max(Roll,21*Pulse(14,24,32,T));
            if (D.StepThrough && !OutsideLeg && Released)
                Roll=FMath::Max(Roll,19*Pulse(7,15,23,T));
            const double TurnTo=D.Hips+(i ? 12 : -12);
            if (T>=5 || !Arriving || FMath::Abs(TurnTo-S.Yaw)>72)
            {
                const double Unwind=Ramp(52,86,FMath::Abs(TurnTo-S.Yaw))*Ramp(.028,.092,L.TimeDown);
                Roll=FMath::Max(Roll,20*Unwind);
            }
            if (Braced && OutsideLeg && T<8)
                Roll=20*Ramp(18,42,(Pelvis-S.Floor)|Travel.GetSafeNormal2D())*Ramp(130,300,Speed);
            if (PreSplit) Roll=10*Ramp(-8,-3,Read);
            if (Roll>6 && !PreSplit)
            {
                const double Twist=FMath::Clamp(TurnTo-S.Yaw,-30.,30.)*Ramp(6,21,FMath::Min(S.Heel,Roll));
                const double NewYaw=S.Yaw+Twist*Step*8;
                S.Floor+=(Forward(S.Yaw)-Forward(NewYaw))*16;
                S.Yaw=NewYaw;
            }
        }
        const double Rate=D.Footage ? 476. : 420.;
        S.Heel+=FMath::Clamp(Roll-S.Heel,-Rate*Step,Rate*Step);
    }

    const double GaitYaw=FMath::Lerp(Yaw,LaneYaw,Run*.88);
    const V Across=Forward(GaitYaw+90);
    auto AtTouchdown=[&](int i)
    {
        const auto& S=Shoes[i];
        return Moving[i] ? FMath::Lerp(S.Floor,S.Goal,Ramp(.76,.97,S.Progress)) : S.Floor;
    };
    const V Separation=AtTouchdown(1)-AtTouchdown(0);
    const double Width=Separation|Across;
    const double CrossoverRoom=Ramp(285,490,FMath::Abs(Travel.Y))*(1-Ramp(-52,-33,T)*(1-Ramp(12,27,T)));
    const double Gap=1-Ramp(19+5*CrossoverRoom,61+20*CrossoverRoom,FMath::Abs(Separation|Forward(GaitYaw)));
    const double Clearance=FMath::Clamp(24-Width,0.,42.)*Gap;
    if (!Hopping && !D.Footage)
    {
        double Freedom[2];
        for (int i=0;i<2;++i)
            Freedom[i]=Moving[i] ? Ramp(0,Legs[i].Tracking ? .35 : .52,Shoes[i].Progress) : 0.;
        const double Total=FMath::Max(1.,Freedom[0]+Freedom[1]);
        for (int i=0;i<2;++i)
        {
            if (!Moving[i]) continue;
            auto& S=Shoes[i];
            auto& L=Legs[i];
            if (S.Progress<.925)
            {
                const V Previous=L.Avoidance;
                L.Avoidance=Across*((i ? 1 : -1)*Clearance*Freedom[i]/Total);
                if (S.Progress>.5 && (L.Tracking || Brace))
                {
                    const V Offset=S.Goal+L.Avoidance-Pelvis-Velocity*((1-S.Progress)*S.Duration);
                    const V Radius(Offset.X,Offset.Y,0);
                    const V Lead=V(Velocity.X,Velocity.Y,0)*.041;
                    const V Land=L.Tracking ? (Lead+(Radius-Lead).GetClampedToMaxSize(34.)).GetClampedToMaxSize(42.)
                        : Radius.GetClampedToMaxSize(54.);
                    L.Avoidance+=(Land-Radius)*Ramp(.5,.85,S.Progress);
                }
                if (L.Tracking && !Moving[1-i])
                {
                    const V GapToPlant=S.Floor+L.Avoidance-Shoes[1-i].Floor;
                    const double Lane=FMath::Lerp(GaitYaw,FMath::Clamp(Travel.Y*.26,-89.,89.),Sprint*Sprint);
                    const V Side=Forward(Lane+90)*(i ? 1. : -1.);
                    const double Distance=GapToPlant.Size2D();
                    const double Crossover=Sprint*(1-Ramp(225,390,FMath::Abs(Travel.X)));
                    const double Retreat=Ramp(85,170,-Travel.X);
                    const double Shift=FMath::Max(0.,24+(7+3*Retreat)*Crossover-(GapToPlant|Side));
                    L.Avoidance+=Side*(Shift*(1-Ramp(22,54,Distance))*Freedom[i]);
                }
                const double Limit=L.Tracking ? 1.8+.5*Ramp(300,460,Speed) : 2.;
                L.Avoidance=Previous+((L.Avoidance-Previous)*.45).GetClampedToMaxSize(Limit);
            }
            S.Floor+=L.Avoidance;
            const V Socket=Pelvis+Velocity*Step+SocketOffset(i,Yaw);
            const V Delta=Ankle(S)-Socket;
            const V Span(Delta.X,Delta.Y,0);
            const double Tuck=Ramp(0,D.Footage ? .027 : .08,S.Progress);
            const double Reach=FMath::Min(55.,FMath::Sqrt(FMath::Max(400.,FMath::Square(80.)-FMath::Square(Delta.Z))));
            S.Floor+=(Span.GetClampedToMaxSize(Reach)-Span)*Tuck;
        }
    }

    const bool Flying=Shoes[0].Progress<1 && Shoes[1].Progress<1;
    if (D.Footage) PlaceFeet(D,Moving,Hopping);
    else if (Flying && !Hopping)
    {
        const double Angle=.5*(Shoes[0].Yaw+Shoes[1].Yaw);
        const V Side=Forward(90+Angle);
        const V Spacing=Ankle(Shoes[1])-Ankle(Shoes[0]);
        const double GapAlong=FMath::Abs(Spacing|Forward(Angle));
        const double GapAcross=Spacing|Side;
        const double Margin=FMath::Clamp(19-GapAcross,0.,12.)*(1-Ramp(15,34,GapAlong))*Ramp(-12,0,GapAcross);
        const double Left=Ramp(0,.155,FMath::Min(Shoes[0].Progress,1-Shoes[0].Progress));
        const double Right=Ramp(0,.155,FMath::Min(Shoes[1].Progress,1-Shoes[1].Progress));
        const V Give=Side*(Margin/FMath::Max(1.,Left+Right));
        Shoes[0].Floor-=Give*Left;
        Shoes[1].Floor+=Give*Right;
    }
    const double GroundTime=FMath::Max(Legs[0].TimeDown,Legs[1].TimeDown);
    const double Absorb=Pulse(0,.061,.153,GroundTime);
    const double Landing=Pulse(.12,.193,.34,SplitTime);
    const double Coil=Pulse(-38,-11,0,T);
    const double Arrival=Ramp(-19,-8,T)*(1-Ramp(-3,9,T));
    const double Impact=(Brace ? 1. : 0.)*Arrival;
    V Target=D.Center;
    const double ReadyHeight=1-Ramp(-41,-16,T)*(1-Ramp(21,43,T));
    Target.Z+=5*ReadyHeight+Run*(3+5*Coil)+4*Impact-3*Run*Absorb-6*Landing;
    if (D.Footage)
    {
        double Total=0, Height=0, Pitch=0, Roll=0, Angle=0, HipTurn=0;
        for (int i=0;i<2;++i)
        {
            const auto& L=Legs[i];
            if (!L.Motion || !L.Tracking) continue;
            const double W=Ramp(0,.23,Shoes[i].Progress)*(1.-Ramp(.8,1.,Shoes[i].Progress));
            Total+=W;
            Height+=W*L.Now.Height;
            Pitch+=W*L.Now.LeanX;
            Roll+=W*L.Now.LeanY;
            Angle+=W*L.Now.Turn;
            HipTurn+=W*L.Now.Hips;
        }
        const double Normalize=1./FMath::Max(1.,Total);
        const double Motion=FMath::Min(1.,Total);
        const double Bearing=Ramp(65,420,Speed);
        const double Body=1.-Ramp(-38,-16,T)*(1.-Ramp(13,33,T));
        const double Spring=Ramp(61,260,Speed)*Body;
        const double Counter=(Ankle(Shoes[1])-Ankle(Shoes[0]))|Travel.GetSafeNormal2D();
        const double Rhythm=FMath::Clamp(Counter/85.,-1.,1.)*Bearing;
        const double HeightAim=88.+FMath::Clamp(Height*Normalize-88.*Motion,-5.,6.)*.78;
        Target.Z=FMath::Lerp(FMath::Min(91.,Target.Z),HeightAim-8.2*Absorb+2.3*Motion,Spring*.85);
        const double Bias=FMath::Clamp(HipTurn*Normalize-Yaw*Motion,-18.,18.);
        D.Hips+=Bias*Spring*.5;
        const V Ahead=G.Effort.GetClampedToMaxSize(1850.)*.0033;
        const double Side=FMath::Clamp(Roll*Normalize,-15.,15.);
        const V Tilt=V(FMath::Clamp(Pitch*Normalize-16*Motion,-8.,5.)*.64,
            .5*Side+FMath::Clamp(Travel.Y*.011,-5.,5.),0)+Ahead;
        const double Recovery=FMath::Clamp(Angle*Normalize-D.Turn*Motion,-24.,24.);
        const double Aim=Recovery*.42+Rhythm*6;
        const V Float=V(-3.1*Bearing,2.8*Rhythm,-Velocity.Z*.028-1.9*Bearing);
        Lean+=(Tilt-Lean)*(Step*18);
        Trunk+=(Aim-Trunk)*(Step*23);
        Shoulder+=(D.Heading*.41+Aim*.7-Shoulder)*(Step*15);
        Swing+=(Float-Swing)*(Step*18);
        Toward+=(Bearing-Toward)*(Step*18);
        Between=G.State==Phase::Result ? Pulse(.02,.46,1.57,G.ResultTime) : 0.;
        Between*=FMath::Min(1.,Ramp(.0,.45,G.ResultTime)*1.8);
        Reset=FMath::Sin(G.Time*5.1)*.82*(1.-Ramp(20.,178.,Speed));
        Target.Y+=Between*5+Reset;
        Target.Z+=Between*4.8;
        Lean.Z=0;
        Swing.X+=Step*(-Reset-4.*Between);
        Swing.Z+=Step*(-Reset*6.-111.*Between);
    }
    if (PreSplit) Target.Z-=D.Footage ? 3*Pulse(-11,-8,-5,Read)-4*Ramp(-7,-2.5,Read) : 4*Pulse(-8,-6,-3,Read);
    const double Settled=1-Ramp(30,250,Speed);
    if (Arriving && !Trouble)
        Target.Y+=Wing*5*Coil*Settled;
    if (T>=10 && T<32 && !Flying)
    {
        const double Drive=Pulse(10,18,29,T);
        const double Loaded=Ramp(.01,.09,Legs[Outside].TimeDown)*Ramp(12,36,Wing*(Shoes[Outside].Floor.Y-Pelvis.Y));
        Target.Y+=Wing*Drive*Loaded*4;
        Target.Z-=Drive*(3+2*Loaded);
    }
    if (D.StepThrough && Released)
        Target+=V(0,-4,-3)*Pulse(6,15,26,T);
    if (Flying)
    {
        if (!Hopping && (Shoes[0].Progress*Shoes[0].Duration<=Step || Shoes[1].Progress*Shoes[1].Duration<=Step))
        {
            const auto& Lead=Shoes[1-LastStep];
            const double Flight=Lead.Duration*(1-Lead.Progress);
            if (D.Footage)
            {
                const V Error=Target-Pelvis;
                const V Pull=V(Error.X,Error.Y,0)*8.;
                V Ahead=Travel+(Intent*(Flight*.43)).GetClampedToMaxSize(143.)+Pull.GetClampedToMaxSize(128.);
                if (!HasTarget && !G.Holding)
                    Ahead=Ahead.GetClampedToMaxSize(FMath::Max(Speed,G.PreviousStick.Size2D()*G.RunCap));
                if (HasTarget && DistanceAhead>=0. && Flight>.028)
                {
                    const V CourseAxis=Travel.GetSafeNormal2D();
                    const double Remaining=FMath::Max(0.,(Course|CourseAxis));
                    const double Maximum=Remaining/(Flight+.056)+35.;
                    Ahead-=CourseAxis*FMath::Max(0.,(Ahead|CourseAxis)-Maximum);
                }
                const V AcrossCourt(Velocity.X,Velocity.Y,0);
                Velocity+=(Ahead-AcrossCourt).GetClampedToMaxSize(161.);
            }
            Velocity.Z=FMath::Lerp(Velocity.Z,981*Flight*.5,.85);
        }
        Pelvis+=Velocity*Step;
        Pelvis.Z-=.5*981*Step*Step;
        Velocity.Z-=981*Step;
    }
    else
    {
        const V Aim=Target-Pelvis;
        const V Correction=(Aim*18.5).GetClampedToMaxSize2D(235.);
        const V Acceleration=(Correction+Travel-Velocity)*74.;
        Velocity+=Acceleration.GetClampedToMaxSize2D(5600.).GetClampedToMaxSize(6100.)*Step;
        Pelvis+=Velocity*Step;
    }
    Yaw+=FMath::Clamp((D.Hips-Yaw)*Step*38,-490*Step,490*Step);
    if (!Flying)
    {
        for (int i=0;i<2;++i)
        {
            const auto& S=Shoes[i];
            if (S.Progress<1 || (D.Footage && Moving[i])) continue;
            const V Socket=SocketOffset(i,Yaw);
            const V Foot=Ankle(S);
            const double Span=V::DistSquared2D(Foot,Pelvis+Socket);
            // The rig reserves two centimetres of bend from the 82.77 cm bind leg.
            const double Ceiling=Foot.Z-Socket.Z+FMath::Sqrt(FMath::Max(0.,FMath::Square(80.7)-Span));
            if (Pelvis.Z>Ceiling)
            {
                Pelvis.Z=Ceiling;
                Velocity.Z=FMath::Min(0.,Velocity.Z);
            }
        }
    }
    if (D.Footage)
    {
        for (int i=0;i<2;++i)
        {
            auto& S=Shoes[i];
            if (!Moving[i]) continue;
            const V Joint=Pelvis+SocketOffset(i,Yaw);
            const V Limb=Ankle(S)-Joint;
            const V Span(Limb.X,Limb.Y,0);
            const double Range=FMath::Sqrt(FMath::Max(100.,FMath::Square(80.55)-FMath::Square(Limb.Z)));
            const V Shift=Span.GetClampedToMaxSize(Range)-Span;
            S.Floor+=Shift;
            Legs[i].Placed+=Shift;
        }
    }
    D.Hips=Yaw;
    D.Center=Pelvis;
    const double Narrow=1-Ramp(18,38,Width);
    for (int i=0;i<2;++i)
    {
        const auto& S=Shoes[i];
        auto& L=Legs[i];
        const double Weight=Ramp(.01,.08,L.TimeDown)*(1-Ramp(5,24,S.Heel));
        const double Facing=FMath::Lerp(Yaw,S.Yaw,.57+.31*Weight)+(i ? 10 : -10)*Narrow;
        const double Correction=FMath::Clamp(FMath::FindDeltaAngleDegrees(Facing,D.Stance.Knee[i]),-27.,27.);
        const double Arc=L.Motion && S.Progress<1 ? L.Now.Knee*FMath::Sin(PI*S.Progress) : 0.;
        const double Direction=Facing+D.Stance.Weight*Correction*.89+.53*Arc;
        L.KneeYaw+=FMath::Clamp((Direction-L.KneeYaw)*Step*39,-480*Step,480*Step);
    }
    SplitTime+=Step;
}

void CourtSteps::PlaceFeet(DriveMotion& D,const bool (&Moving)[2],bool Split)
{
    auto& Shoes=D.Shoes;
    const V Predicted=Pelvis+Velocity*Step;
    const double NextYaw=Yaw+FMath::Clamp((D.Hips-Yaw)*Step*38,-490*Step,490*Step);
    const double Speed=Velocity.Size2D();
    double Weight[2]{};
    for (int i=0;i<2;++i)
    {
        if (!Moving[i]) continue;
        auto& L=Legs[i];
        auto& S=Shoes[i];
        const double Left=(1.-S.Progress)*S.Duration;
        if (!Split && L.Tracking)
        {
            const V Hip=Predicted+V(Velocity.X,Velocity.Y,0)*Left;
            const V Offset=S.Goal-Hip;
            const V Lane(Offset.X,Offset.Y,0);
            const V Lead=V(Velocity.X,Velocity.Y,0)*.038;
            const V Limit=(Lead+(Lane-Lead).GetClampedToMaxSize(36.)).GetClampedToMaxSize(43.);
            S.Floor+=(Limit-Lane)*Ramp(.4,.89,S.Progress);
        }
        const double Spin=FMath::Clamp((S.Yaw-L.Face)/(2.*Step),-619.,619.);
        L.Turning+=FMath::Clamp(Spin-L.Turning,-Step*13800,Step*13800);
        L.Turning=FMath::Clamp(L.Turning,-Left*13800,Left*13800);
        L.Face+=L.Turning*Step;
        S.Yaw=L.Face;
        Weight[i]=Ramp(0,.34,S.Progress);
    }
    const double Mean=.5*(Shoes[0].Yaw+Shoes[1].Yaw);
    const double Angle=FMath::Lerp(Mean,NextYaw,.27);
    const V Along=Forward(Angle), Side=Forward(90+Angle);
    const double Converge=(Forward(Shoes[0].Yaw)-Forward(Shoes[1].Yaw))|Side;
    const double Stop=19.5+FMath::Max(17.*Converge,-6.*Converge);
    V Forecast[2], Free[2];
    for (int i=0;i<2;++i)
    {
        const auto& S=Shoes[i];
        Free[i]=Ankle(S);
        Forecast[i]=Moving[i] ? FMath::Lerp(Free[i],S.Goal,Ramp(.22,.88,S.Progress)) : Free[i];
    }
    auto Clearance=[&](V Gap)
    {
        const double Length=FMath::Abs(Gap|Along);
        return FMath::Clamp(Stop-(Gap|Side),0.,44.)*(1.-Ramp(25,60,Length));
    };
    const double Gap=FMath::Max(Clearance(Free[1]-Free[0]),Clearance(Forecast[1]-Forecast[0]));
    const V Axis=Side*(Gap/FMath::Max(1.,Weight[0]+Weight[1]));
    for (int i=0;i<2;++i)
    {
        if (!Moving[i]) continue;
        auto& L=Legs[i];
        auto& S=Shoes[i];
        const double Left=(1.-S.Progress)*S.Duration;
        const V DesiredLane=Axis*(i ? Weight[1] : -Weight[0]);
        const double Mobility=1.-Ramp(.76,.98,S.Progress);
        L.Avoidance+=((DesiredLane-L.Avoidance)*.44).GetClampedToMaxSize(665.*Step*Mobility);
        S.Floor+=L.Avoidance;
        const V Socket=Predicted+SocketOffset(i,NextYaw);
        const V Radius=Ankle(S)-Socket;
        const V Span(Radius.X,Radius.Y,0);
        const double Reach=FMath::Sqrt(FMath::Max(400.,FMath::Square(80.)-FMath::Square(Radius.Z)));
        S.Floor+=Span.GetClampedToMaxSize(FMath::Min(57.,Reach))-Span;
        const V Point(S.Floor.X,S.Floor.Y,0);
        const double MaxAcceleration=FMath::Lerp(18400.,31200.,Ramp(90,555,Speed));
        const V Desired=(Point-L.Previous)/Step;
        const V Aim=Desired+(L.Previous-L.Placed)*62.;
        const V Change=(Aim-L.PathSpeed)*.56;
        L.PathSpeed+=Change.GetClampedToMaxSize(MaxAcceleration*Step);
        L.PathSpeed=L.PathSpeed.GetClampedToMaxSize(FMath::Min(1540.,MaxAcceleration*Left));
        L.Placed+=L.PathSpeed*Step;
        L.Previous=Point;
        S.Floor=V(L.Placed.X,L.Placed.Y,S.Floor.Z);
    }
    const double FloorGap=FMath::Min(Stop-.8,29.);
    double RootWeight=0, Weights[2]{};
    for (int i=0;i<2;++i)
    {
        if (Moving[i])
        {
            Weights[i]=.08+Ramp(.0,.12,Shoes[i].Progress)*(1.-.69*Ramp(.7,1.,Shoes[i].Progress));
            RootWeight+=Weights[i];
        }
    }
    if (RootWeight>0.)
    {
        const V FreeSpace=Ankle(Shoes[1])-Ankle(Shoes[0]);
        const double Longitudinal=FMath::Abs(FreeSpace|Along);
        const double Minimum=FloorGap-1.1*FMath::Max(0.,Longitudinal-16.);
        const double Deficit=FMath::Max(0.,Minimum-(FreeSpace|Side))*(1.-Ramp(29,52,Longitudinal));
        for (int i=0;i<2;++i)
        {
            if (!Moving[i]) continue;
            auto& S=Shoes[i];
            auto& L=Legs[i];
            const V Normal=i ? Side : -Side;
            const double Adjust=FMath::Min(1.66,Deficit*Weights[i]/RootWeight);
            S.Floor+=Normal*Adjust;
            L.Placed+=Normal*Adjust;
            const double Closing=FMath::Max(0.,-L.PathSpeed|Normal);
            L.PathSpeed+=Normal*FMath::Min(Closing,42.*Adjust);
        }
    }
}

void CourtSteps::CarryRacket(Pose& P,double Frame) const
{
    const double Blend=1.-Ramp(-55,-26,Frame)*(1-Ramp(20,46,Frame));
    if (Blend<=0.) return;
    const V Back=P.Chest-P.Hip;
    const V Spine=(Back+Lean*Blend).GetSafeNormal();
    const FQuat Body=FQuat::FindBetweenNormals(Back.GetSafeNormal(),Spine);
    const FQuat Turn(V::UpVector,FMath::DegreesToRadians(Trunk*Blend));
    const FQuat Grip(V::UpVector,FMath::DegreesToRadians(Shoulder*Blend));
    const FQuat Tilt(V::RightVector,FMath::DegreesToRadians((1.8*Swing.Z+3.*Toward+32.*Between+Reset*2.)*Blend));
    const V Chest=P.Hip+Spine*48;
    const V Lead=Grip.RotateVector(P.Hands[1]-P.Chest+Swing*Blend);
    const FQuat Carry=Grip*Tilt;
    for (int i=0;i<2;++i)
    {
        P.Shoulders[i]=Chest+Body.RotateVector(Turn.RotateVector(P.Shoulders[i]-P.Chest));
        P.Elbows[i]=Chest+Body.RotateVector(Turn.RotateVector(P.Elbows[i]-P.Chest));
    }
    P.Hands[0]=Chest+Lead+Carry.RotateVector(P.Hands[0]-P.Hands[1]);
    P.Hands[1]=Chest+Lead;
    P.FreePalm=Carry.RotateVector(P.FreePalm);
    P.Axis=Carry.RotateVector(P.Axis);
    P.Face=Carry.RotateVector(P.Face);
    P.Racket=P.Hands[1]+P.Axis*Racquet::PalmToCenter;
    P.Turn+=Trunk*Blend;
    P.Chest=Chest;
    P.Head=Chest+Spine*22;
}

void CourtSteps::GuideKnees(Pose& P) const
{
    const V Separation=P.Ankles[1]-P.Ankles[0];
    const double Narrow=1-Ramp(28,63,Separation.Size2D());
    const double Cross=FMath::Max(0.,10-(Separation|Forward(P.Hips+90)));
    const double Passing=FMath::Lerp(Narrow,1.,.52*Ramp(12,51,Cross));
    const double Splay=Passing*FMath::Clamp((Legs[0].KneeYaw-Legs[1].KneeYaw)*.45+Cross*.78+3,0.,39.);
    const double Sweep=FMath::Clamp(-Separation.X*.78,-17.,17.)*Ramp(15,46,Cross);
    for (int i=0;i<2;++i)
    {
        P.Knees[i]=P.Hip+SocketOffset(i,P.Hips)+Forward(Legs[i].KneeYaw+Sweep+(i ? Splay : -Splay))*45;
    }
}
}
