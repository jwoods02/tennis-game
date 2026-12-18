#include "Practice.h"

namespace Tennis
{
AthleteLimits AthleteLimits::For(int Preset)
{
    if (Preset==0) return {630,2160,2060,1920};
    if (Preset==1) return {575,1610,1500,1370};
    return {};
}

const TCHAR* Name(Footwork StepType)
{
    static const TCHAR* Labels[]={TEXT("Ready"),TEXT("First step"),TEXT("Shuffle"),TEXT("Crossover"),
        TEXT("Sprint"),TEXT("Retreat"),TEXT("Brake"),TEXT("Reverse"),TEXT("Split step"),
        TEXT("Approach"),TEXT("Load"),TEXT("Strike"),TEXT("Land"),TEXT("Recover")};
    return Labels[int(StepType)];
}

const TCHAR* Name(StrokeForm Style)
{
    static const TCHAR* Labels[]={TEXT("Block"),TEXT("Control"),TEXT("Drive"),TEXT("Running"),TEXT("Stretch"),TEXT("Jammed")};
    return Labels[int(Style)];
}

double TennisAthlete::PhaseTime(const Practice& G) const
{
    return G.State==Phase::Incoming && (G.Holding || G.Committed) ? -G.ContactIn() : G.Swing-G.Duration;
}

double TennisAthlete::StrokeWeight(const Practice& G) const
{
    if (!Plan.Valid()) return 0.;
    const double T=PhaseTime(G);
    return FMath::SmoothStep(-Plan.Lead-.12,-Plan.Lead+.08,T)*(1.-FMath::SmoothStep(Plan.Exit,Plan.Exit+.19,T));
}

void TennisAthlete::ReadOpponent(Practice& G,double Left)
{
    if (Left>.195 || Left<.06 || SplitCooldown>0 || G.TurnPlant.Active() ||
        G.Velocity.Size2D()>226 || StrokeWeight(G)>.16) return;
    const auto& Bank=*G.Settings.Athletes;
    double Best=BIG_NUMBER;
    for (int Index : Bank.Splits)
    {
        const auto& C=Bank.Clips[Index];
        const double Cost=(C.Velocity(-.12)-G.Velocity).Size2D()+.5*C.Velocity(0).Size2D()+
            .64*FMath::Abs(C.At(0).Joint(4).X-C.At(0).Joint(3).X);
        if (Cost>=Best) continue;
        Best=Cost;
        Split=Index;
    }
    SplitTime=.012-Left;
    SplitCooldown=.66;
}

FVector TennisAthlete::Recover(Practice& G,double Left,FVector Stick,bool Automatic)
{
    ReadOpponent(G,Left);
    if (AimHeld)
    {
        if ((Stick|LastAim)<.44 || (Stick-LastAim).Size2D()>.56 || PhaseTime(G)>.38) AimHeld=false;
        else Stick=FVector::ZeroVector;
    }
    if (!Automatic && !Stick.IsNearlyZero() && PhaseTime(G)<Plan.Exit)
    {
        FirstStep=Stick;
        RecoveryTime=Plan.Exit+.075;
    }
    if (!Automatic && PhaseTime(G)<RecoveryTime && Stick.IsNearlyZero()) Stick=FirstStep;
    const double Help=Automatic ? 1. : .01*G.Settings.Help.Recovery;
    if (Help<=0 || !Stick.IsNearlyZero()) return Stick;
    const FVector Gap=Recovery-G.Player;
    const double Distance=Gap.Size2D();
    const double Need=Distance/FMath::Max(.24,Left-.28);
    const double Gather=FMath::Sqrt(2.*1350*Distance);
    const double Set=FMath::SmoothStep(.045,.31,Left);
    const double Speed=FMath::Min3(Gather,Distance*9.,FMath::Min(490.,75.+Need*1.34));
    G.Destination=Recovery;
    return Gap.GetSafeNormal2D()*(Set*Speed/G.RunCap*Help);
}

void TennisAthlete::Plant(Practice& G,FVector Desired,FVector& Next,double Brake)
{
    auto& P=G.TurnPlant;
    const double Entry=G.Velocity.Y;
    const auto& Bank=*G.Settings.Athletes;
    const bool WantsTurn=Entry*Desired.Y<0 && FMath::Abs(Desired.Y)>95.;
    const bool Gather=FMath::Abs(Desired.Y)<65 && FMath::Abs(Entry)>300;
    if (!P.Active())
    {
        if (FMath::Abs(Entry)<235 || FMath::Abs(Entry)<1.4*FMath::Abs(G.Velocity.X) ||
            (!WantsTurn && !Gather) || StrokeWeight(G)>.48) return;
        P.Entry=Entry;
        Reversing=WantsTurn;
        P.Duration=FMath::Clamp(FMath::Abs(Entry)/Brake*(Reversing ? 1.04 : .94),.165,.43);
        P.Time=-P.Duration;
        const int Side=P.Side();
        double Best=BIG_NUMBER;
        for (int Index : Bank.Turns[Side])
        {
            const auto& C=Bank.Clips[Index];
            const FVector Foot=C.At(0).Joint(13+Side);
            for (double Rate : {.86,1.,1.12,1.24})
            {
                const double Start=-P.Duration*Rate;
                const double Approach=C.Velocity(Start).Y*Rate;
                if (Approach*Entry<=0) continue;
                const double Fit=FMath::Clamp(Entry/Approach,.78,1.28);
                const double Distance=-C.Position(Start).Y*Fit;
                const double Error=FMath::Abs(Distance-.54*Entry*P.Duration);
                const double Cost=Error+.24*FMath::Abs(Approach-Entry)+.08*FMath::Abs(C.Velocity(.22).Y*Rate-Desired.Y)+
                    FMath::Abs(FMath::Abs(Foot.Y)-56.)+FMath::Abs(Rate-1.)*64+
                    ((Support&C.At(Start).Support()) ? 0. : 12.);
                if (Cost>=Best) continue;
                Best=Cost;
                Pivot=Index;
                TurnRate=Rate;
                TurnScale=Fit;
            }
        }
        if (Best==BIG_NUMBER) { P.Time=1; return; }
        P.StopY=G.Player.Y+FMath::Lerp(.5*Entry*P.Duration,-Bank.Clips[Pivot].Position(-P.Duration*TurnRate).Y*TurnScale,.54);
    }
    if (Pivot==INDEX_NONE || (Desired.Y*P.Entry>0 && FMath::Abs(Desired.Y)>165) || StrokeWeight(G)>.58)
    {
        P.Time=1;
        return;
    }
    if (Desired.Y*P.Entry<0 && FMath::Abs(Desired.Y)>85) Reversing=true;
    const auto& Clip=Bank.Clips[Pivot];
    P.Time+=Step;
    const double Measured=Clip.Velocity(P.Time*TurnRate).Y*TurnScale*TurnRate;
    if (P.Time<0)
    {
        const double U=1.+P.Time/P.Duration;
        const double Blend=.54*FMath::SmoothStep(0.,.3,U)*(1.-FMath::SmoothStep(.68,1.,U));
        const double Wanted=FMath::Lerp(P.Entry*(1.-U),Measured,Blend);
        Next.Y=Entry+FMath::Clamp(Wanted-Entry,-Brake*1.35*Step,Brake*1.35*Step);
    }
    else if (Reversing && Measured*Desired.Y>0)
    {
        const double Push=FMath::Min(FMath::Abs(Measured),FMath::Abs(Desired.Y))*FMath::Sign(Desired.Y);
        const double Difference=FMath::Clamp(Push-Entry,-Brake*Step,Brake*Step);
        Next.Y=FMath::Lerp(Next.Y,Entry+Difference,.65*(1.-FMath::SmoothStep(.09,.24,P.Time)));
    }
}

void TennisAthlete::UpdateBody(Practice& G,FVector Desired,FVector Before)
{
    const double Speed=G.Velocity.Size2D();
    const double T=PhaseTime(G);
    const double Weight=StrokeWeight(G);
    const bool Braking=(G.Velocity|Desired)<Speed*Speed-6000.;
    const FVector Heading=G.Velocity.GetSafeNormal2D();
    const bool Chasing=G.State==Phase::Incoming && (G.Holding || G.Committed);
    const bool SplitStep=Split!=INDEX_NONE && SplitTime<.20;
    Moving=Speed<16 ? 0 : Moving+Step;
    FeetPhase=FMath::Fmod(FeetPhase+Step*(1.52+.00155*Speed),1.);
    const int Standing=FeetPhase<.5 ? 1 : 2;
    Support=Speed<70 ? 3 : Speed>270 && FMath::Fmod(FeetPhase,.5)>.36 ? 0 : Standing;
    const MotionClip* Clip=nullptr;
    double Sample=0;
    if (Weight>.48)
    {
        const bool Stride=Plan.TravelWeight>.52;
        Clip=&G.Settings.Athletes->Clips[Stride ? Plan.Stride : Plan.Shot];
        Sample=T*(Stride ? Plan.StrideRate : Plan.Rate);
    }
    else if (G.TurnPlant.Active())
    {
        Clip=&G.Settings.Athletes->Clips[Pivot];
        Sample=G.TurnPlant.Time*TurnRate;
    }
    else if (SplitStep)
    {
        Clip=&G.Settings.Athletes->Clips[Split];
        Sample=SplitTime;
    }
    const double Face=FMath::Atan2(Heading.Y,FMath::Max(.16,Heading.X))*FMath::SmoothStep(158.,482.,Speed);
    double HipGoal=Face*.87, ShoulderGoal=Face*.75;
    if (Clip)
    {
        const auto& F=Clip->At(Sample);
        Support=F.Support();
        const FVector Pelvis=F.Joint(10)-F.Joint(9);
        const auto& Upper=Weight>.48 ? G.Settings.Athletes->Clips[Plan.Shot].At(T*Plan.Rate) : F;
        const FVector Across=Upper.Joint(4)-Upper.Joint(3);
        HipGoal=FMath::Atan2(-Pelvis.X,Pelvis.Y);
        ShoulderGoal=FMath::Atan2(-Across.X,Across.Y);
    }
    Hips=FMath::UnwindRadians(Hips+FMath::Clamp(FMath::UnwindRadians(HipGoal-Hips),-9.*Step,9.*Step));
    Shoulders=FMath::UnwindRadians(Shoulders+FMath::Clamp(FMath::UnwindRadians(ShoulderGoal-Shoulders),-17.*Step,17.*Step));
    G.Effort=FMath::Lerp(G.Effort,(G.Velocity-Before)/Step,.065);
    const double Strain=FMath::SmoothStep(250.,1940.,G.Effort.Size2D());
    Momentum=FMath::Clamp(Speed/G.RunCap,0.,1.);
    Load=FMath::Lerp(Load,Support ? FMath::Max(Strain,FMath::SmoothStep(-.34,-.13,T)*(1.-FMath::SmoothStep(-.09,.05,T))*Weight) : 0.,.081);
    const double Stability=1.-.51*Momentum-.21*Strain-(Support ? 0. : .12);
    G.Balance=FMath::Lerp(G.Balance,Stability,.048);

    const Footwork Next=Weight>.40 ? (T<-.10 ? Footwork::Load : T<.105 ? Footwork::Strike : Footwork::Land) :
        G.TurnPlant.Active() ? (Reversing ? Footwork::Reverse : Footwork::Stop) :
        SplitStep ? Footwork::Split : Chasing ? Footwork::Approach : Braking ? Footwork::Stop :
        Speed<16 ? Footwork::Ready : Moving<.155 ? Footwork::Launch :
        Heading.X<-.62 ? Footwork::Retreat : G.State==Phase::Outgoing ? Footwork::Recover :
        Speed<275 ? Footwork::Shuffle : Speed<448 ? Footwork::Crossover : Footwork::Sprint;
    StepTime=Next==Action ? StepTime+Step : 0.;
    Action=Next;
}

void TennisAthlete::Move(Practice& G,FVector Stick)
{
    const auto Profile=AthleteLimits::For(G.Settings.Get(Setting::Movement));
    const double Grip=G.B.Court.Traction;
    const FVector Before=G.Velocity;
    const double Speed=Before.Size2D();
    const double T=PhaseTime(G);
    const bool Tracking=G.State==Phase::Incoming && (G.Holding || G.Committed) && Plan.Valid();
    if (G.State==Phase::Feeding && Plan.Valid() && T<0.)
    {
        G.Player=Plan.Target+Plan.Path(*G.Settings.Athletes,T+Step);
        G.Velocity=Plan.Pace(*G.Settings.Athletes,T+Step);
        UpdateBody(G,G.Velocity,Before);
        return;
    }
    const bool Landing=Plan.Valid() && !Tracking && T>=0 && T<Plan.Exit+.19;
    SplitCooldown-=Step;
    SplitTime+=Step;
    if (SplitTime>.23 || Speed>300 || G.TurnPlant.Active() || StrokeWeight(G)>.3) Split=INDEX_NONE;

    FVector Desired=Stick.GetClampedToMaxSize(1.)*G.RunCap;
    if (Tracking) Desired=ApproachVelocity(G,-T);
    else if (Landing)
    {
        const double Exit=FMath::SmoothStep(Plan.Exit-.085,Plan.Exit+.11,T);
        Desired=FMath::Lerp(Plan.Pace(*G.Settings.Athletes,T),Desired,Exit);
    }
    if (Tracking && G.Assist && !G.Running)
    {
        const FVector Offset=G.Player-G.LoadPosition;
        const FVector Out=Offset.GetSafeNormal2D();
        const double Left=FMath::Max(0.,G.Help().Steps-Offset.Size2D());
        const double Brake=Profile.Brake*Grip*(.80+.002*G.Settings.Help.Brake);
        const double Limit=FMath::Min(Left*18.,FMath::Sqrt(1.55*Brake*Left));
        Desired-=Out*FMath::Max(0.,(Desired|Out)-Limit);
    }
    const FVector Heading=Desired.GetSafeNormal2D();
    const double Cap=G.RunCap*(1.-.34*FMath::Square(FMath::Min(0.,Heading.X)));
    Desired=Desired.GetClampedToMaxSize(Cap);
    const bool Slow=(Before|Desired)<Speed*Speed;
    const bool Turn=(Before|Desired)<0;
    const bool Air=Split!=INDEX_NONE && SplitTime>-.052 && SplitTime<.067;
    const double PlantPower=Air ? .18 : Split!=INDEX_NONE && SplitTime>=.067 ? 1.14 : 1.;
    const double Lateral=Heading.Y*(Support==1 ? 1 : Support==2 ? -1 : 0);
    const double Drive=Profile.Drive*(1.-.59*FMath::Clamp(Speed/Profile.Speed,0.,1.));
    const double Brake=(Turn ? Profile.Turn : Profile.Brake);
    const double Gather=Tracking && G.Assist ? .85+.003*G.Settings.Help.Brake : 1.;
    const double Force=Slow ? Brake*Gather : Drive*(1.+.085*Lateral);
    FVector Next=Before+(Desired-Before).GetClampedToMaxSize(Force*Grip*PlantPower*Step);
    Plant(G,Desired,Next,Brake*Grip);
    G.Velocity=Next.GetClampedToMaxSize(G.RunCap);
    const FVector Old=G.Player;
    G.Player+=(G.Velocity+Before)*(.5*Step);
    G.Player.X=FMath::Clamp(G.Player.X,-BackLimit,-605.);
    G.Player.Y=FMath::Clamp(G.Player.Y,-685.,685.);
    if (G.Player.X<=-BackLimit || G.Player.X>=-605.) G.Velocity.X=0;
    if (FMath::Abs(G.Player.Y)>=685.) { G.Velocity.Y=0; G.TurnPlant.Time=1; }
    if (Tracking)
    {
        const double Travel=FVector::Dist2D(Old,G.Player);
        if (G.Running) G.CarryDistance+=Travel; else G.AssistDistance+=Travel;
    }
    Direction=Heading;
    UpdateBody(G,Desired,Before);
}
}
