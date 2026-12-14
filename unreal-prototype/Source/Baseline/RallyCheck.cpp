#include "Practice.h"

namespace Tennis
{
namespace
{
FVector Reverse(FVector V) { return {-V.X,-V.Y,V.Z}; }

Ball Opposite(Ball B)
{
    for (FVector* Value : {&B.P,&B.V,&B.Spin,&B.Bounce,&B.Court.Wind}) *Value=Reverse(*Value);
    return B;
}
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
        G.Assist=true;
        G.State=Phase::Incoming;
        G.Player=R.Start;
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
    Cross.Assist=true;
    Cross.State=Phase::Incoming;
    Cross.PreviousStick={0,1,0};
    Cross.Side=-1;
    Cross.Player.Y=-220;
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

static bool CheckMixedRally()
{
    Rally A, B;
    A.Random.Initialize(712673);
    B.Random.Initialize(712673);
    Practice First, Repeat;
    bool Left=false, Right=false, Deep=false, Short=false;
    for (int i=0;i<24;++i)
    {
        A.Start(First);
        B.Start(Repeat);
        if (!First.FirstBounce || First.HitFrame<=First.FirstBounce || First.B.V!=Repeat.B.V ||
            First.B.Spin!=Repeat.B.Spin || First.Setup!=Repeat.Setup) return false;
        const FVector Bounce=First.Path[First.FirstBounce];
        Left|=Bounce.Y<-150;
        Right|=Bounce.Y>150;
        Deep|=Bounce.X<-815;
        Short|=Bounce.X>-720;
        First.Press(Stroke::Slice);
        if (!First.Holding || First.Return!=Stroke::Slice) return false;
    }
    if (!Left || !Right || !Deep || !Short) return false;
    A.Level=B.Level=1;
    A.Start(First);
    B.Start(Repeat);
    int Hits=0;
    for (int i=0;i<240*45;++i)
    {
        const Event Result=A.Tick(First,{},true);
        if (Result!=B.Tick(Repeat,{},true) || First.B.P!=Repeat.B.P || First.Player!=Repeat.Player) return false;
        if (Result==Event::Hit) ++Hits;
    }
    UE_LOG(LogTemp,Display,TEXT("Mixed rally: %d hits, %d completed points"),Hits,A.Played);
    return Hits>1 && A.Score()==B.Score();
}

static bool CheckRallyControl()
{
    const FVector Stick(0,-1,0);
    for (int Level : {0,1})
    {
        Rally Start;
        Start.Level=Level;
        Start.Random.Initialize(314159);
        Practice Feed;
        Start.Start(Feed);
        for (int AutoFrames : {0,Start.ReadFrames+24,Feed.HitFrame+12})
        {
            Rally Match=Start;
            Practice Near=Feed;
            for (int i=0;i<AutoFrames;++i) Match.Tick(Near,Stick,true);
            if (AutoFrames && (Near.Destination.IsNearlyZero() || Near.RunCap<500 || Near.Holding)) return false;
            if (Match.FarReceiving!=(AutoFrames>Feed.HitFrame)) return false;
            if (AutoFrames && !Match.FarReceiving && ((Near.Setup-Near.Player)|Near.Velocity)<=0) return false;
            Practice Direct=Near;
            Direct.Assist=true;
            Direct.RunCap=Athletics::For(Direct.Settings).Top;
            Direct.Destination=FVector::ZeroVector;
            for (int i=0;i<192;++i)
            {
                Direct.Tick(Stick);
                Match.Tick(Near,Stick,false);
                if (!Near.Destination.IsNearlyZero() || Match.Opponent.Destination.IsNearlyZero() ||
                    Near.Player!=Direct.Player || Near.Velocity!=Direct.Velocity) return false;
            }
            if (Near.Velocity.Y>-.95*Direct.RunCap) return false;
        }
    }
    return true;
}

static bool CheckCourtPace()
{
    int Wings[2]{}, Strokes[4]{}, Chases=0, Shuffles=0, Recoveries=0, Settled=0;
    double Low=200, High=0;
    for (int Level : {0,1})
    {
        Rally Match;
        Match.Level=Level;
        Match.Random.Initialize(Level ? 380119 : 712673);
        Practice Near;
        Match.Start(Near);
        FVector From{};
        double Approach=0, RecoveryPeak=0;
        for (int i=0;i<240*42;++i)
        {
            const bool Far=Match.FarReceiving, Between=Match.Restart>0;
            const Event E=Match.Tick(Near,{},true);
            if (Between || Match.Restart>0)
            {
                Approach=RecoveryPeak=0;
                continue;
            }
            const auto& Receiver=Far ? Match.Opponent : Near;
            const auto& Sender=Far ? Near : Match.Opponent;
            if (Receiver.Destination.IsNearlyZero() || Sender.Destination.IsNearlyZero()) return false;
            Approach=FMath::Max(Approach,Receiver.Velocity.Size2D());
            RecoveryPeak=FMath::Max(RecoveryPeak,Sender.Velocity.Size2D());
            if (E!=Event::Hit) continue;
            ++Wings[int(Receiver.Side>0)];
            ++Strokes[int(Receiver.Return)];
            Low=FMath::Min(Low,Receiver.ContactHeight);
            High=FMath::Max(High,Receiver.ContactHeight);
            Chases+=Approach>450;
            Shuffles+=Approach>100 && Approach<300;
            const double HomeGap=FVector::Dist2D(From,Sender.Destination);
            if (Match.Hits>1 && HomeGap>120)
            {
                ++Recoveries;
                Settled+=RecoveryPeak<390 && Sender.Velocity.Size2D()<95 &&
                    FVector::Dist2D(Sender.Player,Sender.Destination)<HomeGap-65;
            }
            From=Receiver.Player;
            Approach=RecoveryPeak=0;
        }
    }
    UE_LOG(LogTemp,Display,TEXT("Court pace: wings %d/%d, strokes %d/%d/%d/%d, heights %.1f to %.1f, chases %d shuffles %d settled %d/%d"),
        Wings[0],Wings[1],Strokes[0],Strokes[1],Strokes[2],Strokes[3],Low,High,Chases,Shuffles,Settled,Recoveries);
    return Wings[0]>=6 && Wings[1]>=6 && Strokes[0] && Strokes[1] && Strokes[2] && Strokes[3] &&
        Low<72 && High>105 && Chases>=3 && Shuffles>=3 && Recoveries>=8 && Settled*2>Recoveries;
}

static bool CheckPlayThrough()
{
    for (bool Far : {false,true})
    for (int Kind=0;Kind<4;++Kind)
    {
        Rally Match;
        Practice Near;
        Match.Start(Near);
        Match.FarReceiving=Far;
        Practice& Receiver=Far ? Match.Opponent : Near;
        Practice& Sender=Far ? Near : Match.Opponent;
        Sender.State=Phase::Outgoing;
        Receiver.State=Phase::Incoming;
        Receiver.HitFrame=Receiver.FirstBounce=0;
        Receiver.B=Ball{};
        const bool Net=Kind==0, Wide=Kind==1, Long=Kind==2;
        Receiver.B.P=Net ? FVector(8,0,62) : FVector(Long ? -1250 : -1100,Wide ? 430 : 0,4);
        Receiver.B.V=Net ? FVector(-2400,0,-100) : FVector(-1800,0,-430);
        const Event E=Match.Tick(Near,{},false);
        if (Net)
        {
            if (E!=Event::Net || Receiver.B.V.X<=0 || Receiver.B.P.X<=0) return false;
        }
        else if (E!=Event::Bounce || Receiver.B.V.Z<=0) return false;
        const bool Winner=!Net && !Wide && !Long;
        if (Match.Played!=int(!Winner)) return false;
        const FVector AtCall=Near.B.P;
        bool Fence=false;
        for (int i=0;i<240*3 && Near.FeedNumber==1;++i)
        {
            const Event Next=Match.Tick(Near,{},false);
            if (!i && Near.B.P==AtCall) return false;
            if (Next==Event::Fence)
            {
                if (Receiver.B.V.X<=0 || FMath::Abs(Receiver.B.P.X+BackFence-BallRadius)>.01) return false;
                Fence=true;
            }
            if (Near.FeedNumber==1 && Near.B.P!=Reverse(Match.Opponent.B.P)) return false;
        }
        if (Near.FeedNumber!=2 || Match.Played!=1 || Match.Points[Winner ? !Far : Far]!=1 || Fence==Net) return false;
    }
    Ball Side;
    Side.P={200,SideFence-5,80};
    Side.V={200,1100,15};
    return Side.Advance()==Event::Fence && Side.V.Y<0 && Side.V.Size()<500;
}

static bool CheckEarlyLoad()
{
    for (int Wing : {-1,1})
    {
        Practice G;
        G.Assist=true;
        G.Settings.Values[int(Setting::Movement)]=1;
        G.RunCap=Athletics::For(G.Settings).Top;
        G.Receive({.Width=Wing*300.,.Pace=1930});
        if (G.Side!=Wing || FVector::Dist2D(G.Player,G.Setup)<220) return false;
        const FVector Start=G.Player, Run(0,Wing,0);
        const FVector Forecast=G.ProjectReach(Run);
        const int Contact=G.HitFrame;
        if (!G.Press(Stroke::Topspin,Run)) return false;
        for (int i=0;i<60;++i) G.Tick(-Run);
        const double Load=G.Charge;
        if (!G.Press(Stroke::Slice) || G.Charge!=Load || G.Return!=Stroke::Slice) return false;
        while (G.ReleaseIn>0) G.Tick(-Run);
        if (G.Press(Stroke::Flat) || G.Charge!=1 || G.Side!=Wing || G.HitFrame!=Contact) return false;
        G.Release();
        while (G.Frame<Contact) G.Tick(-Run);
        if (G.State!=Phase::Outgoing || G.Return!=Stroke::Slice || G.Aim.Y*Wing>-.95 ||
            !(G.Contact-G.Player).Equals(Forecast,.01) || FVector::Dist2D(G.Player,Start)<210) return false;
    }
    return true;
}

static bool CheckRetreat()
{
    Practice G;
    G.Assist=true;
    G.Settings.Values[int(Setting::Movement)]=2;
    G.RunCap=Athletics::For(G.Settings).Top;
    G.State=Phase::Incoming;
    G.Player={-1039.86,36.85,0};
    G.Velocity={-267.54,163.01,0};
    G.B.P={201.5,348.28,353};
    G.B.V={-1321.17,-257.05,26.59};
    G.B.Spin={4.02,-38.72,-34.72};
    G.Predict();
    G.Plan();
    for (int i=0;i<47;++i) G.Tick(i<14 ? FVector(-.97,.22,0) : FVector::ZeroVector);
    if (!G.Press(Stroke::Flat,{0,-.66,0})) return false;
    const int Planned=G.HitFrame;
    const FVector Contact=G.Contact;
    for (int i=0;i<720 && G.State==Phase::Incoming;++i)
    {
        if (G.Holding && G.ReleaseIn<=0) G.Release();
        G.Tick({0,-.66,0});
    }
    UE_LOG(LogTemp,Display,TEXT("Retreat on lob: %s, %.0f ms from apex at %.0f cm, %.0f cm travelled, %s"),
        G.WindowName(),G.FromApex()*1000,G.Contact.Z,G.CarryDistance,*G.Feedback);
    return G.State==Phase::Outgoing && G.Frame==Planned && G.Contact.Equals(Contact,.01) &&
        G.FromApex()>ApexBand && G.Path.IsValidIndex(G.ApexFrame) && G.Contact.Z<G.Path[G.ApexFrame].Z && G.CarryDistance>300 && G.InGreen();
}

static bool CheckLaterContact()
{
    Practice G;
    G.State=Phase::Incoming;
    G.Assist=true;
    G.Player.X=-1280;
    G.B.P={-590,99,82};
    G.B.V={-1100,0,270};
    G.B.Bounces=1;
    G.Predict();
    constexpr int First=100;
    if (G.Path.Num()<=First+28) return false;
    G.FirstBounce=1;
    G.HitFrame=First;
    G.Contact=G.Path[First];
    G.Setup=G.Contact-FVector(50,99,G.Contact.Z);
    const FVector Forecast=G.ProjectReach();
    if (!G.Press() || G.HitFrame<=First || G.HitFrame>First+28 || G.Side!=1) return false;
    const int Planned=G.HitFrame;
    for (int i=0;i<Planned;++i)
    {
        if (G.Holding && G.ReleaseIn<=0) G.Release();
        G.Tick({});
    }
    return G.State==Phase::Outgoing && G.Frame==Planned && (G.Contact-G.Player).Equals(Forecast,.01);
}

static bool CheckShortReturn()
{
    for (bool FarReceiving : {false,true})
    {
        Rally Match;
        Practice Near;
        Match.Started=true;
        Match.FarReceiving=FarReceiving;
        Practice& Receiver=FarReceiving ? Match.Opponent : Near;
        Receiver.State=Phase::Incoming;
        Receiver.B.P={60,0,BallRadius+1};
        Receiver.B.V={-1200,0,-400};
        if (Match.Tick(Near,{},false)!=Event::Bounce || Match.Points[int(FarReceiving)]!=1 ||
            !Near.Feedback.EndsWith(TEXT("Short"))) return false;
    }
    return true;
}

bool CheckRally()
{
    if (!CheckShortReturn()) return false;
    const bool Early=CheckEarlyLoad() && CheckLaterContact() && CheckRetreat(), Through=CheckPlayThrough();
    UE_LOG(LogTemp,Display,TEXT("Rally inputs: early load %d play through %d"),Early,Through);
    const bool Load=CheckRunningLoad(), Mixed=CheckMixedRally(), Control=CheckRallyControl(), Court=CheckCourtPace();
    UE_LOG(LogTemp,Display,TEXT("Rally checks: load %d mixed %d control %d pace %d"),Load,Mixed,Control,Court);
    Practice Running;
    Running.State=Phase::Outgoing;
    Running.Assist=true;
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
        Wide.Assist=true;
        Wide.Receive({.Width=Side*425.*1880/2320});
        const FVector Start=Wide.Player;
        for (int i=0;i<72;++i) Wide.Tick({});
        if (FVector::Dist2D(Wide.Player,Start)>.1) return false;
        Practice Stationary=Wide;
        Stationary.Press();
        for (int i=0;i<600 && Stationary.State==Phase::Incoming;++i)
        {
            if (Stationary.Holding && Stationary.ReleaseIn<=0) Stationary.Release();
            Stationary.Tick({});
            const double Travel=FVector::Dist2D(Stationary.Player,Start);
            if (Travel>AdjustmentLimit+1) return false;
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
    HighBall.Assist=true;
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
    Player.Receive({.Width=99.*1880/2320});
    for (int i=0;i<240*8 && Human.Hits<2;++i)
    {
        if (i==90) Player.Press();
        if (Player.Holding && Player.ReleaseIn<=0) Player.Release();
        Human.Tick(Player,Player.Holding ? FVector(0,.4,0) : FVector::ZeroVector,false);
        if (Human.Played) return false;
    }
    UE_LOG(LogTemp,Display,TEXT("Rally exchange: %d hits"),Human.Hits);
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
    UE_LOG(LogTemp,Display,TEXT("Rally mix: topspin %d flat %d slice %d lob %d, mean horizontal pace %.1f"),
        Strokes[0],Strokes[1],Strokes[2],Strokes[3],PaceSum/FMath::Max(1,Returns[0]+Returns[1]));
    return Early && Through && Load && Mixed && Control && Court && Match.Longest>=5 && Returns[1]>5 && Low<65 && Match.Played>8 &&
        Strokes[0] && Strokes[1] && Strokes[2] && Strokes[3];
}
}
