#include "TennisAthlete.h"
#include "Practice.h"

namespace Tennis
{
bool TennisAthlete::Prepare(Practice& G,Stroke Type,FVector Stick)
{
    if (G.State!=Phase::Incoming || G.Committed || G.HitFrame<=G.Frame+1 || !G.FirstBounce ||
        !G.Path.IsValidIndex(G.HitFrame) || (G.Released && !G.Holding)) return false;
    if (G.Holding && (Type==G.Return || G.ContactIn()<=G.Settings.Help.Commitment*.001)) return false;
    if (!G.Holding)
    {
        G.LoadPosition=G.Player;
        G.Aim=FVector::ZeroVector;
        G.Holding=true;
        G.Controlled=false;
        G.Racket={};
        G.AssistDistance=G.CarryDistance=0;
        G.MissReason.Reset();
        Held=0;
        Forecast=false;
        LastAim=Stick;
        AimHeld=false;
        RecoveryTime=0;
        LastIntent=Stick;
    }
    const auto Previous=G.Return;
    const auto Before=Plan;
    G.Return=Type;
    Intercept(G,LastIntent);
    if (!Plan.Valid())
    {
        G.Return=Previous;
        if (Held>0) Plan=Before;
        else
        {
            G.Holding=false;
            G.MissReason=TEXT("Too late to swing");
        }
        return false;
    }
    return true;
}

void TennisAthlete::Commit(Practice& G)
{
    if (!G.Holding) return;
    G.Holding=false;
    G.Released=true;
    G.Committed=G.HitFrame>G.Frame && G.State==Phase::Incoming;
    if (!G.Committed) { G.MissReason=TEXT("Late release"); return; }
    G.Controlled|=Held<.153 && G.ContactIn()>.16;
    G.Error=G.Controlled ? 0. : -G.ReleaseIn;
    G.Duration=G.ContactIn();
    G.Swing=0;
    if (G.Controlled)
    {
        G.Charge=FMath::Min(.34,G.Charge);
        if (G.Duration>.44 && Plan.TravelWeight<.46 && Plan.Form!=StrokeForm::Stretch)
        {
            const auto Full=Plan;
            Intercept(G,LastIntent);
            if (!Plan.Valid()) Plan=Full;
        }
        const auto& Clip=G.Settings.Athletes->Clips[Plan.Shot];
        for (double T=FMath::Max(.155,Plan.Exit-.115);T<Plan.Exit;T+=.01)
        {
            if (Plan.TravelWeight>.38 || !Clip.At(T*Plan.Rate).Support()) continue;
            Plan.Exit=T;
            break;
        }
        if (Plan.Form==StrokeForm::Drive) Plan.Form=StrokeForm::Rally;
    }
    if (!G.Controlled && G.Duration<.16 && Plan.Form!=StrokeForm::Stretch && Plan.Form!=StrokeForm::Crowded)
        Plan.Form=StrokeForm::Block;
    if (G.Duration<=.22 || !G.Controlled) G.ForecastRacket();
}

const TCHAR* TennisAthlete::ReachIssue(const Practice& G,FVector Reach) const
{
    const double Width=Reach.Y*G.Side;
    const double Stretch=G.Assist ? G.Help().Reach*.01 : .80;
    const double High=FMath::SmoothStep(117.,175.,Reach.Z);
    const double Backhand=G.Side<0 && G.Return!=Stroke::Slice ? 1. : 0.;
    const double Arm=FMath::Square((Reach.X-27.)/78.)+FMath::Square(Width/(136.-Backhand*15.+Stretch*14.));
    if (Reach.Z>159.+19.*Stretch) return TEXT("Too high");
    if (Reach.Z<38.-16.*Stretch) return TEXT("Too low");
    if (Reach.X<14.-26.*Stretch) return TEXT("Move back");
    if (Width<27.-18.*Stretch) return G.Side>0 ? TEXT("Move left") : TEXT("Move right");
    if (Arm+.21*High>1.04)
    {
        if (Reach.X>80.) return TEXT("Move forward");
        return G.Side>0 ? TEXT("Move right") : TEXT("Move left");
    }
    return nullptr;
}

Event TennisAthlete::Advance(Practice& G,FVector Stick)
{
    G.Time+=Step;
    if (G.Holding)
    {
        Held+=Step;
        const double HeadStart=G.Assist ? FMath::Min(G.Frame*Step,G.Settings.Help.Preparation*.001) : 0.;
        const double Set=FMath::Lerp(.76,1.,G.Balance);
        G.Charge=FMath::Clamp((Held+HeadStart)/.66,0.,1.)*Set;
        if (G.Assist && G.Settings.Help.Automatic && G.ContactIn()<=.15)
        {
            G.Controlled=true;
            Commit(G);
        }
    }
    const bool TapAim=G.Committed && G.Controlled && G.ContactIn()>.19;
    if (G.Holding || TapAim)
    {
        const double Smoothing=G.Assist ? G.Settings.Help.Aim*.0013 : .04;
        const double Filter=1.-FMath::Exp(-Step/FMath::Max(.004,Smoothing));
        G.Aim=FMath::Lerp(G.Aim,Stick,Filter);
        LastAim=Stick;
    }
    if (G.Assist && G.Committed && G.ContactIn()<.15 && Stick.Size2D()>.38 && (Stick-LastAim).Size2D()>.62)
    {
        FirstStep=Stick;
        RecoveryTime=Plan.Exit+.075;
    }
    if (G.Committed && G.ContactIn()<=.19 && !Forecast) G.ForecastRacket();
    G.PreviousStick=Stick;
    Move(G,Stick);
    G.Swing+=Step;
    if (G.State==Phase::Result)
    {
        G.ResultTime+=Step;
        return Event::None;
    }
    if (G.State!=Phase::Incoming) return Event::None;
    const Event E=G.B.Advance();
    ++G.Frame;
    if (E==Event::Net || E==Event::Fence) return E;
    if (G.B.Bounces>=2 || G.Frame>1200) return Event::Miss;
    if (!G.FirstBounce || !G.HitFrame) return E;
    if (!G.Holding && !G.Committed && !G.Released && G.Frame%12==0 && G.ContactIn()>.26)
        FindWindow(G);
    G.ReleaseIn=G.ContactIn()-ShotLead;
    if (G.Holding && G.Frame>=G.HitFrame)
    {
        G.Holding=false;
        G.Duration=G.Swing;
        G.MissReason=TEXT("Release to swing");
        return Event::Miss;
    }
    if (!G.Committed || G.Frame<G.HitFrame) return E;
    const Event Result=G.Strike();
    if (Result==Event::Hit)
    {
        AimHeld=G.Assist && LastAim.Size2D()>.62;
        Recovery=FVector(-1265.-FMath::Min(120.,FMath::Abs(G.Contact.Y)*.18),
            FMath::Clamp(-G.Racket.Intended.V.Y*.052,-105.,105.),0);
    }
    return Result;
}
}
