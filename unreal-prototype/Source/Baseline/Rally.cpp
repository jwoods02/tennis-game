#include "Practice.h"

namespace Tennis
{
namespace
{
FVector Reverse(FVector V) { return {-V.X,-V.Y,V.Z}; }

Ball Opposite(Ball B)
{
    B.P=Reverse(B.P);
    B.V=Reverse(B.V);
    B.Spin=Reverse(B.Spin);
    B.Bounce=Reverse(B.Bounce);
    B.Court.Wind=Reverse(B.Court.Wind);
    return B;
}
}

void Rally::Start(Practice& Near)
{
    const auto Settings=Near.Settings;
    const double Time=Near.Time;
    Near=Practice{};
    Near.Settings=Settings;
    Near.Time=Time;
    Near.FeedNumber=Played;
    Near.Feed();
    Opponent=Practice{};
    Opponent.B=Opposite(Near.B);
    Opponent.State=Phase::Outgoing;
    Near.Rallying=Opponent.Rallying=true;
    Hits=0;
    Started=true;
    FarReceiving=false;
    Restart=0;
    ReleaseAt=0;
    Placement=FVector(0,.4,0);
}

void Rally::Award(int Winner)
{
    ++Played;
    ++Points[Winner];
    if (Points[Winner]>=4 && Points[Winner]-Points[1-Winner]>=2)
    {
        ++Games[Winner];
        Points[0]=Points[1]=0;
    }
}

FString Rally::Score() const
{
    const TCHAR* Names[]={TEXT("0"),TEXT("15"),TEXT("30"),TEXT("40")};
    const FString P=FMath::Min(Points[0],Points[1])>=3 ?
        FString(Points[0]==Points[1] ? TEXT("Deuce") : Points[0]>Points[1] ? TEXT("Ad you") : TEXT("Ad CPU")) :
        FString::Printf(TEXT("%s : %s"),Names[Points[0]],Names[Points[1]]);
    return FString::Printf(TEXT("YOU %d : %d CPU     %s     Rally %d"),Games[0],Games[1],*P,Hits);
}

Event Rally::Tick(Practice& Near,FVector Stick,bool Demo)
{
    if (!Started) return Event::None;
    if (Restart>0)
    {
        Near.Tick({});
        Opponent.Tick({});
        Restart-=Step;
        if (Restart<=0) Start(Near);
        return Event::None;
    }
    Practice& Receiver=FarReceiving ? Opponent : Near;
    Practice& Sender=FarReceiving ? Near : Opponent;
    const FVector Home=FVector(-1220,0,0)-Sender.Player;
    const FVector Recover=Sender.Swing-Sender.Duration>.3 ? (Home/95).GetClampedToMaxSize(1.) : FVector::ZeroVector;
    Sender.Tick(FarReceiving && !Demo ? Stick : Recover);
    if (FarReceiving || Demo)
    {
        const FVector Gap=Receiver.Setup-Receiver.Player;
        Stick=Receiver.Frame<38 ? FVector::ZeroVector : (Gap/75).GetClampedToMaxSize(1.);
        if (Receiver.HitFrame && Receiver.ReleaseIn<.54 && Receiver.ReleaseIn>0 && !Receiver.Committed)
            Receiver.Press();
        if (Receiver.Holding)
        {
            Receiver.IgnoreStick=false;
            Stick=Placement;
            if (Receiver.ReleaseIn<=ReleaseAt) Receiver.Release();
        }
    }
    const Event E=Receiver.Tick(Stick);
    Sender.B=Opposite(Receiver.B);
    const bool Out=E==Event::Bounce && Receiver.B.Bounces==1 &&
        (Receiver.B.Bounce.X>=0 || Receiver.B.Bounce.X < -Baseline-3.35 || FMath::Abs(Receiver.B.Bounce.Y)>Sideline+3.35);
    if (Out || E==Event::Net || E==Event::Miss)
    {
        const bool Fault=Out || E==Event::Net;
        const int Winner=Fault ? int(FarReceiving) : int(!FarReceiving);
        Award(Winner);
        Near.Feedback=FString::Printf(TEXT("%s   /   %s"),Winner ? TEXT("CPU point") : TEXT("Your point"),
            Out ? TEXT("Out") : E==Event::Net ? TEXT("Net") : TEXT("No return"));
        Near.State=Opponent.State=Phase::Result;
        Near.Holding=Opponent.Holding=false;
        Near.Pace=0;
        Restart=1.65;
    }
    else if (E==Event::Hit)
    {
        Longest=FMath::Max(Longest,++Hits);
        FarReceiving=!FarReceiving;
        Sender.State=Phase::Incoming;
        Sender.Frame=Sender.HitFrame=0;
        Sender.Feedback.Reset();
        Sender.Predict();
        if (Sender.FirstBounce) Sender.Plan();
        else Sender.ReleaseIn=4;
        if (FarReceiving || Demo)
        {
            const bool Defensive=Sender.Contact.Z<65 || FVector::Dist2D(Sender.Setup,Sender.Player)>300;
            Sender.Settings.Values[int(Setting::Return)]=Defensive ? Random.RandRange(2,3) : Random.RandRange(0,3);
            const double Direction=FMath::Abs(Receiver.Player.Y)>95 ? FMath::Sign(Receiver.Player.Y) :
                (Random.FRand()<.5 ? -1. : 1.);
            Placement=FVector(Random.FRandRange(-.72f,.7f),Direction*Random.FRandRange(.15f,.92f),0);
            ReleaseAt=Random.FRandRange(-.038f,.038f);
        }
    }
    return E;
}

bool CheckRally()
{
    Rally Human;
    Practice Player;
    Human.Start(Player);
    for (int i=0;i<240*8 && Human.Hits<2;++i)
    {
        if (i==90) Player.Press();
        if (Player.Holding && Player.ReleaseIn<=0) Player.Release();
        Human.Tick(Player,Player.Holding ? FVector(0,.4,0) : FVector::ZeroVector,false);
        if (Human.Played) return false;
    }
    if (Human.Hits!=2 || Human.FarReceiving) return false;
    for (int i=0;i<240*6 && !Human.Played;++i) Human.Tick(Player,{},false);
    if (Human.Points[1]!=1) return false;
    for (int i=0;i<420;++i) Human.Tick(Player,{},false);
    if (Player.State!=Phase::Incoming || Human.Hits!=0) return false;
    Rally Match;
    Practice Near;
    for (int i=0;i<6;++i) Match.Award(i%2);
    if (!Match.Score().Contains(TEXT("Deuce"))) return false;
    Match.Award(0);
    Match.Award(0);
    if (Match.Games[0]!=1 || Match.Points[0]) return false;
    Match.Start(Near);
    int Returns[2]{};
    double Low=200,High=0;
    for (int i=0;i<240*180;++i)
    {
        if (Match.Tick(Near,{},true)!=Event::Hit) continue;
        const auto& Hitter=Match.FarReceiving ? Near : Match.Opponent;
        ++Returns[int(!Match.FarReceiving)];
        Low=FMath::Min(Low,Hitter.ContactHeight);
        High=FMath::Max(High,Hitter.ContactHeight);
        if (FVector::Dist(Near.B.P,Reverse(Match.Opponent.B.P))>.01) return false;
    }
    UE_LOG(LogTemp,Display,TEXT("Rally test: %d/%d hits, longest %d, heights %.1f to %.1f cm, %d points"),
        Returns[0],Returns[1],Match.Longest,Low,High,Match.Played-8);
    return Match.Longest>=5 && Returns[1]>5 && High>120 && Low<65 && Match.Played>8;
}
}
