#include "Practice.h"

namespace Tennis
{
namespace
{
FVector Reverse(FVector V) { return {-V.X,-V.Y,V.Z}; }

FVector Recovery(const Practice& P)
{
    const FVector Home=FVector(-1220,P.Aim.Y*95,0)-P.Player;
    return P.Swing-P.Duration>.3 ? (Home/95).GetClampedToMaxSize(1.) : FVector::ZeroVector;
}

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
    Near.Rallying=Near.Assist=true;
    Near.ReadFrom=Near.Player;
    Near.Feed();
    Opponent=Practice{};
    Opponent.B=Opposite(Near.B);
    Opponent.State=Phase::Outgoing;
    Opponent.Rallying=true;
    Decision=TEXT("feed");
    Hits=0;
    Started=true;
    FarReceiving=false;
    Restart=0;
    ReleaseAt=0;
    Placement=FVector(0,.4,0);
}

void Rally::ChooseReturn(Practice& Receiver,const Practice& Sender)
{
    const double Gap=FVector::Dist2D(Receiver.Setup,Receiver.Player);
    const double Run=FVector::Dist2D(Receiver.ReadFrom,Receiver.Setup);
    const double Pressure=FMath::Max(FMath::SmoothStep(140.,345.,Gap),FMath::SmoothStep(230.,490.,Run));
    const double Predicted=Sender.Player.Y+.18*Sender.Velocity.Y;
    const bool WrongFoot=FMath::Abs(Sender.Velocity.Y)>190 && Random.FRand()<.38;
    const double Open=FMath::Abs(Predicted)>70 ? FMath::Sign(Predicted) :
        (Receiver.Contact.Y>0 ? -1. : 1.);
    const double Direction=WrongFoot ? FMath::Sign(Sender.Velocity.Y) : Open;
    const bool Low=Receiver.Contact.Z<56;
    const bool Attack=Pressure<.35 && Receiver.Contact.Z>75 && Receiver.Contact.X>-1220;
    const Stroke Choice=Pressure>.72 || (Low && Pressure>.36) ? Stroke::Slice : Attack ? Stroke::Flat : Stroke::Topspin;
    Decision=Choice==Stroke::Slice ? TEXT("defend deep") : WrongFoot ? TEXT("wrong foot") :
        Attack ? TEXT("attack open court") : Low ? TEXT("lift low ball") : TEXT("move opponent");
    const bool Club=Level==0 && &Receiver==&Opponent;
    const double Width=(Choice==Stroke::Slice ? .45 : Attack ? 1. : .92)*(Club ? .78 : 1.);
    Placement=FVector(Choice==Stroke::Slice ? .5 : Random.FRandRange(-.85f,.52f),
        Direction*Width*Random.FRandRange(.76f,1.f),0);
    Receiver.Settings.Values[int(Setting::Return)]=int(Choice);
    Receiver.Return=Choice;
    ReleaseAt=Random.FRandRange(-1.f,1.f)*(.087+.125*Pressure+(Club ? .04 : 0.));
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
    const FVector Recover=Recovery(Sender);
    Near.Assist=!Demo;
    const bool Club=Level==0 && FarReceiving;
    Opponent.RunCap=Level==0 ? 510 : 640;
    Sender.Tick(FarReceiving && !Demo ? Stick : Recover);
    if (FarReceiving || Demo)
    {
        const FVector Gap=Receiver.Setup-Receiver.Player;
        const int Reaction=Club ? 72 : 42;
        Stick=Receiver.Frame<Reaction ? Recovery(Receiver) : (Gap/75).GetClampedToMaxSize(1.);
        if (Receiver.HitFrame && Receiver.Frame>=Reaction && Receiver.ReleaseIn<(Club ? .39 : .57) && Receiver.ReleaseIn>0 &&
            !Receiver.Committed && !Receiver.Holding)
        {
            Receiver.Press();
            if (Receiver.Holding) ChooseReturn(Receiver,Sender);
        }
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
        (Receiver.B.Bounce.X>=0 || Receiver.B.Bounce.X < -Baseline-BallRadius || FMath::Abs(Receiver.B.Bounce.Y)>Sideline+BallRadius);
    if (Out || E==Event::Net || E==Event::Miss)
    {
        const bool Fault=Out || E==Event::Net;
        const int Winner=Fault ? int(FarReceiving) : int(!FarReceiving);
        Award(Winner);
        if (!Fault && Receiver.MissReason.IsEmpty())
            Receiver.MissReason=Receiver.Holding ? TEXT("Late release") : !Receiver.HitFrame ? TEXT("No reachable bounce") :
                TEXT("No swing");
        Near.Feedback=FString::Printf(TEXT("%s   /   %s"),Winner ? TEXT("CPU point") : TEXT("Your point"),
            Out ? TEXT("Out") : E==Event::Net ? TEXT("Net") : *Receiver.MissReason);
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
        Sender.Rescued=false;
        Sender.AssistDistance=0;
        Sender.CarryDistance=0;
        Sender.ReadFrom=Sender.Player;
        Sender.MissReason.Reset();
        Sender.Error=0;
        Sender.Feedback.Reset();
        Sender.Predict();
        if (Sender.FirstBounce) Sender.Plan();
        else Sender.ReleaseIn=4;
    }
    return E;
}

static bool CheckRunningLoad()
{
    struct Run { FVector Start, Velocity, Goal; int Frames, Release; int Wing=-1; };
    // Positions and velocities at load from three marked backhands. Foot phase is approximate.
    const Run Cases[]={
        {{-1250,-83,0},{0,-438,0},{-1234,-258,0},120,76},
        {{-1328,-62,0},{-23,-320,0},{-1361,-256,0},89,32},
        {{-1348,238,0},{-210,589,0},{-1327,183,0},122,84},
        {{-1248,220,0},{0,640,0},{-1270,193,0},57,36,1}
    };
    for (const Run& R : Cases)
    {
        Practice G;
        G.Rallying=G.Assist=true;
        G.State=Phase::Incoming;
        G.Player=R.Start;
        for (auto& Foot : G.Feet) Foot.At+=R.Start-FVector(-1250,0,0);
        G.Velocity=R.Velocity;
        G.PreviousStick=R.Velocity.GetSafeNormal2D();
        G.Setup=R.Goal;
        G.Side=R.Wing;
        G.HitFrame=R.Frames;
        G.Contact=R.Goal+FVector(50,R.Wing>0 ? 99 : -81,60);
        G.Press();
        for (;G.Frame<G.HitFrame;++G.Frame)
        {
            G.ReleaseIn=(G.HitFrame-G.Frame)*Step-Windup;
            if (G.Frame==R.Release) G.Release();
            G.Move(G.PreviousStick);
            G.Footwork();
            G.Swing+=Step;
        }
        G.B.P=G.Contact;
        G.B.Bounces=1;
        const bool Hit=G.Strike()==Event::Hit;
        UE_LOG(LogTemp,Display,TEXT("Load check: carry %.0f assist %.0f gap %.0f cm: %s"),G.CarryDistance,
            G.AssistDistance,FVector::Dist2D(G.Player,G.Setup),Hit ? TEXT("hit") : *G.MissReason);
        if (G.AssistDistance>AdjustmentLimit+.01 || (R.Velocity.Y<0 && (!Hit || G.CarryDistance<100))) return false;
        if (R.Wing>0 && !Hit) return false;
        if (R.Wing<0 && R.Velocity.Y>0 && (Hit || G.MissReason!=TEXT("Move left"))) return false;
    }
    Practice Cross;
    Cross.Rallying=Cross.Assist=true;
    Cross.State=Phase::Incoming;
    Cross.PreviousStick={0,1,0};
    Cross.Side=-1;
    Cross.Player.Y=-220;
    for (auto& Foot : Cross.Feet) Foot.At.Y+=Cross.Player.Y;
    Cross.FirstBounce=1;
    Cross.HitFrame=101;
    Cross.Setup=Cross.Player;
    Cross.Contact=Cross.Player+FVector(50,-81,98);
    Cross.B.P=Cross.Contact+FVector(550,0,100);
    Cross.B.V={-1250,0,0};
    Cross.B.Bounces=1;
    Cross.Press();
    for (int i=0;i<64;++i) Cross.Tick({0,1,0});
    Cross.Release();
    Cross.B.P=Cross.Contact;
    Cross.B.V={-1250,0,40};
    Cross.B.Bounces=1;
    if (Cross.Strike()!=Event::Hit) return false;
    for (int i=0;i<600;++i)
    {
        const Event E=Cross.B.Advance();
        if (E==Event::Net) return false;
        if (E!=Event::Bounce) continue;
        UE_LOG(LogTemp,Display,TEXT("Crosscourt bounce: depth %.0f width %.0f cm"),Cross.B.Bounce.X,Cross.B.Bounce.Y);
        return Cross.B.Bounce.Y>350 && Cross.B.Bounce.Y<Sideline && Cross.B.Bounce.X<850;
    }
    return false;
}

bool CheckRally()
{
    if (!CheckRunningLoad()) return false;
    Practice Running;
    Running.State=Phase::Outgoing;
    Running.Rallying=Running.Assist=true;
    Running.Swing=Running.Duration;
    Running.Velocity.Y=235;
    Running.RunOut=1;
    for (int i=0;i<58;++i) Running.Tick(FVector(0,-1,0));
    const double PlantY=Running.Player.Y;
    if (PlantY<10 || Running.Velocity.Y<0) return false;
    for (int i=0;i<65;++i) Running.Tick(FVector(0,-1,0));
    if (Running.Player.Y>=PlantY-30) return false;
    UE_LOG(LogTemp,Display,TEXT("Rally plant: momentum %.1f cm, then stick reversal %.1f cm"),PlantY,PlantY-Running.Player.Y);
    for (int Side : {-1,1})
    {
        Practice Wide;
        Wide.Rallying=Wide.Assist=true;
        Wide.Settings.Values[int(Setting::Placement)]=Side>0 ? 4 : 5;
        Wide.Feed();
        const FVector Start=Wide.Player;
        for (int i=0;i<72;++i) Wide.Tick({});
        if (FVector::Dist2D(Wide.Player,Start)>.1) return false;
        Practice Stationary=Wide;
        Stationary.Press();
        for (int i=0;i<600 && Stationary.State==Phase::Incoming;++i)
        {
            if (Stationary.Holding && Stationary.ReleaseIn<=0) Stationary.Release();
            const double Until=(Stationary.HitFrame-Stationary.Frame)*Step;
            Stationary.Tick({});
            const double Travel=FVector::Dist2D(Stationary.Player,Start);
            if (Travel>(Until>AdjustmentWindow ? .1 : AdjustmentLimit+.1)) return false;
        }
        if (Stationary.State!=Phase::Result || Stationary.AssistDistance<40) return false;
        for (int i=0;i<180 && FVector::Dist2D(Wide.Player,Wide.Setup)>195;++i)
            Wide.Tick((Wide.Setup-Wide.Player).GetSafeNormal2D());
        Wide.Press();
        for (int i=0;i<600 && Wide.State==Phase::Incoming;++i)
        {
            if (Wide.Holding && Wide.ReleaseIn<.14) Wide.Release();
            Wide.Tick(FVector::ZeroVector);
        }
        UE_LOG(LogTemp,Display,TEXT("Rally wide %d: %s, assist %.1f cm, gap %.1f cm"),Side,*Wide.Feedback,
            Wide.AssistDistance,FVector::Dist2D(Wide.Player,Wide.Setup));
        if (Wide.State!=Phase::Outgoing || !Wide.Rescued || Wide.AssistDistance>AdjustmentLimit+.01) return false;
        Rally Recovery;
        Recovery.Started=Recovery.FarReceiving=true;
        Recovery.Opponent.State=Phase::Incoming;
        Recovery.Opponent.B=Opposite(Wide.B);
        Recovery.Opponent.Predict();
        Recovery.Opponent.Plan();
        const FVector AtHit=Wide.Player;
        const FVector ReverseStick(0,-Side,0);
        for (int i=0;i<55;++i) Recovery.Tick(Wide,ReverseStick,false);
        if (FVector::Dist2D(AtHit,Wide.Player)>3) return false;
        Practice Neutral=Wide;
        Rally Idle=Recovery;
        for (int i=0;i<75;++i)
        {
            Recovery.Tick(Wide,ReverseStick,false);
            Idle.Tick(Neutral,{},false);
        }
        if (FVector::Dist2D(AtHit,Neutral.Player)>3 || (AtHit.Y-Wide.Player.Y)*Side<40) return false;
    }
    Practice HighBall;
    HighBall.Rallying=HighBall.Assist=true;
    HighBall.State=Phase::Incoming;
    HighBall.B=Ball::Launch({1180,0,110},{-820,200,0},1270,195,Conditions{});
    HighBall.Predict();
    double BaselineHeight=0;
    for (const FVector& P : HighBall.Path)
        if (P.X<=-1200) { BaselineHeight=P.Z; break; }
    HighBall.Plan();
    for (int i=0;i<300 && FVector::Dist2D(HighBall.Setup,HighBall.Player)>65;++i)
        HighBall.Tick(((HighBall.Setup-HighBall.Player)/130).GetClampedToMaxSize(1.));
    HighBall.Press();
    for (int i=0;i<900 && HighBall.State==Phase::Incoming;++i)
    {
        if (HighBall.Holding && HighBall.ReleaseIn<=0) HighBall.Release();
        HighBall.Tick({});
    }
    UE_LOG(LogTemp,Display,TEXT("Rally rescue: high ball %.1f cm at baseline, contact %.1f cm"),BaselineHeight,HighBall.ContactHeight);
    if (HighBall.State!=Phase::Outgoing || BaselineHeight<120 || HighBall.ContactHeight>BaselineHeight) return false;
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
    int Strokes[4]{};
    double PaceSum=0;
    double Low=200,High=0;
    for (int i=0;i<240*180;++i)
    {
        if (Match.Tick(Near,{},true)!=Event::Hit) continue;
        const auto& Hitter=Match.FarReceiving ? Near : Match.Opponent;
        ++Returns[int(!Match.FarReceiving)];
        ++Strokes[int(Hitter.Return)];
        PaceSum+=Hitter.B.V.Size2D()*.036;
        Low=FMath::Min(Low,Hitter.ContactHeight);
        High=FMath::Max(High,Hitter.ContactHeight);
        if (FVector::Dist(Near.B.P,Reverse(Match.Opponent.B.P))>.01) return false;
    }
    UE_LOG(LogTemp,Display,TEXT("Rally test: %d/%d hits, longest %d, heights %.1f to %.1f cm, %d points"),
        Returns[0],Returns[1],Match.Longest,Low,High,Match.Played-8);
    UE_LOG(LogTemp,Display,TEXT("Rally mix: topspin %d flat %d slice %d loop %d, mean horizontal pace %.1f"),
        Strokes[0],Strokes[1],Strokes[2],Strokes[3],PaceSum/FMath::Max(1,Returns[0]+Returns[1]));
    return Match.Longest>=5 && Returns[1]>5 && Low<65 && Match.Played>8 &&
        Strokes[0] && Strokes[1] && Strokes[2] && !Strokes[3];
}
}
