#include "Practice.h"
#include "ShotReview.h"
#include "AthleteClock.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"

namespace Tennis
{
namespace
{
Practice Player(const AthleteBank& Bank)
{
    Practice P;
    P.Settings.Athletes=&Bank;
    P.Settings.Values[int(Setting::Movement)]=2;
    P.RunCap=AthleteLimits::For(2).Speed;
    P.Assist=true;
    return P;
}

bool ClockChecks()
{
    for (int Rate : {30,60,120})
    {
        AthleteClock Clock;
        double Wall=0, Court=0, Peak=0;
        for (int I=0;I<Rate*4;++I)
        {
            const double Frame=I==Rate ? .08734 : I==2*Rate ? .046 : 1./Rate;
            const double Time=Clock.Advance(Frame);
            Wall+=Frame;
            Court+=Time;
            Peak=FMath::Max(Peak,Time);
        }
        UE_LOG(LogTemp,Display,TEXT("Athlete clock: %d Hz, peak %.2f ms, drift %.4f ms"),Rate,Peak*1000,(Court-Wall)*1000);
        if (FMath::Abs(Court-Wall)>.0001 || Peak>FMath::Max(.028,1.42/Rate)) return false;
    }
    return true;
}

bool CourtMovement(const AthleteBank& Bank)
{
    bool Passed=true;
    for (int Side : {-1,1})
    {
        Practice Run=Player(Bank);
        const FVector Right(0,Side,0);
        int FirstMeter=0;
        for (int I=1;I<=168;++I)
        {
            Run.Move(Right);
            if (!FirstMeter && FMath::Abs(Run.Player.Y)>100) FirstMeter=I;
        }
        const double Entry=Side*Run.Player.Y;
        Practice Stop=Run;
        double Outside=0;
        int Reverse=0;
        for (int I=1;I<=216;++I)
        {
            Run.Move(-Right);
            Stop.Move({});
            if (I==12 && (!Run.Motion.Reversing || Stop.Motion.Reversing || !Stop.TurnPlant.Active())) Passed=false;
            if (Run.Velocity.Y*Side<0 && !Reverse) Reverse=I;
            Outside=FMath::Max(Outside,Side*Run.Player.Y);
        }
        const double Overshoot=Outside-Entry;
        UE_LOG(LogTemp,Display,TEXT("Athlete move: side %d first metre %.3fs, turn %.3fs, outside %.1f, settle %.1f, recovery %.1f"),
            Side,FirstMeter*Step,Reverse*Step,Overshoot,Side*Stop.Player.Y,Side*Run.Player.Y);
        Passed&=Reverse>0 && Reverse*Step<.53 && FirstMeter*Step>.27 && FirstMeter*Step<.58 &&
            Stop.Velocity.Size2D()<.01 && Run.Velocity.Y*Side< -430;
    }
    return Passed;
}

struct ReturnTrial
{
    Stroke Type=Stroke::Topspin;
    FVector Aim{};
    double Load=1., Release=0;
    bool Tap=false, Hold=false;
};

ShotReview ReturnBall(Practice& G,const ReturnTrial& Trial)
{
    bool Pressed=false;
    ShotReview Review;
    for (int I=0;I<1150;++I)
    {
        ShotInput Input;
        if (!Pressed && G.ContactIn()<=Trial.Load)
        {
            Input.Pressed=int(Trial.Type);
            Pressed=true;
        }
        if (Pressed)
        {
            Input.Stick=Trial.Aim;
            if (!Trial.Tap && (Trial.Hold || G.ReleaseIn>Trial.Release)) Input.Held=1<<int(Trial.Type);
        }
        Input.Apply(G);
        const auto E=G.Tick(Input.Stick);
        if (E==Event::Hit || E==Event::Miss || E==Event::Fence || E==Event::Net) break;
    }
    Review.Measure(G);
    return Review;
}

bool ControlChecks(const AthleteBank& Bank)
{
    Practice Feed=Player(Bank);
    Feed.Settings.Help=ShotAssists::Profile(0);
    Feed.Receive({.Width=92,.From=92});
    bool Passed=true;
    auto Expect=[&](bool Value,const TCHAR* Label)
    {
        if (!Value)
        {
            Passed=false;
            UE_LOG(LogTemp,Error,TEXT("Athlete input failed: %s"),Label);
        }
    };
    const auto Soft=ShotInput::ReadStick(.12,.16);
    const auto CutAcross=ShotInput::ReadStick(.8,-.6);
    Expect(ShotInput::ReadStick(.08,-.10).IsZero() && Soft.Size()>.05 && Soft.Size()<.1 &&
        Soft.GetSafeNormal().Equals(FVector(.6,.8,0)) && CutAcross.Equals(FVector(.8,-.6,0)) &&
        ShotInput::ReadStick(.69,.69).IsUnit(),TEXT("radial analog movement"));
    const FVector Left(0,-1,0),Right(0,1,0);
    Practice Power=Feed, Placement=Feed, Slice=Feed, Lob=Feed, Flat=Feed, Automatic=Feed;
    const auto Drive=ReturnBall(Power,{.Aim=Left});
    const auto Tap=ReturnBall(Placement,{.Aim=Left,.Tap=true});
    const auto Cut=ReturnBall(Slice,{.Type=Stroke::Slice,.Aim=Right});
    const auto High=ReturnBall(Lob,{.Type=Stroke::Lob});
    const auto Fast=ReturnBall(Flat,{.Type=Stroke::Flat,.Aim=Right});
    const auto Safe=ReturnBall(Automatic,{.Hold=true});
    UE_LOG(LogTemp,Display,TEXT("Athlete choices: %.1f km/h control lands %.0f x %.0f, %.1f drive %.0f x %.0f, %.1f flat, spin %.0f/%.0f/%.0f rpm, lob %.0f cm over net"),
        Tap.Pace,Tap.Landing.X,Tap.Landing.Y,Drive.Pace,Drive.Landing.X,Drive.Landing.Y,Fast.Pace,Drive.Spin,Fast.Spin,Cut.Spin,High.Net);
    Expect(Drive.Hit && Tap.Hit && Placement.Controlled && !Power.Controlled && Drive.Pace>Tap.Pace+7,TEXT("power and touch"));
    for (int Side : {-1,1})
    {
        Practice Swing=Player(Bank);
        Swing.Receive({.Width=Side*91.,.From=Side*91.});
        Practice Short=Swing;
        const auto Full=ReturnBall(Swing,{});
        const auto Touch=ReturnBall(Short,{.Tap=true});
        if (!Full.Hit || !Touch.Hit) return false;
        const auto& A=Swing.Motion.Plan;
        const auto& B=Short.Motion.Plan;
        UE_LOG(LogTemp,Display,TEXT("Athlete effort %d: full %.2f exit %.3f s, control %.2f exit %.3f s"),
            Side,Bank.Clips[A.Shot].Effort,A.Exit,Bank.Clips[B.Shot].Effort,B.Exit);
        Expect(A.Shot!=B.Shot && Bank.Clips[A.Shot].Effort>Bank.Clips[B.Shot].Effort && A.Exit>B.Exit,
            TEXT("swing and recovery contrast"));
    }
    Expect(Tap.Landing.Y< -225 && Tap.Landing.X+65<Drive.Landing.X && Fast.Landing.Y>225,TEXT("direction and angle"));
    Expect(Cut.Hit && Cut.Spin<0 && Fast.Hit && Drive.Spin>Fast.Spin+330,TEXT("spin and cut"));
    Expect(High.Hit && High.Net>Drive.Net+95 && High.Pace<Drive.Pace,TEXT("lob trajectory"));
    Expect(Safe.Hit && Automatic.Controlled && Safe.Pace<Drive.Pace &&
        Automatic.Motion.Plan.Form==StrokeForm::Rally && !Automatic.Rescued,TEXT("prepared hold to rally"));
    Practice Early=Feed, Late=Feed, OnTime=Feed, Never=Feed, Reflex=Feed;
    for (auto* G : {&Early,&Late,&OnTime,&Never,&Reflex}) G->Settings.Help=ShotAssists::Profile(2);
    const auto Clean=ReturnBall(OnTime,{});
    const auto Before=ReturnBall(Early,{.Release=.145});
    const auto After=ReturnBall(Late,{.Release=-.145});
    const auto Wait=ReturnBall(Never,{.Hold=true});
    const auto Block=ReturnBall(Reflex,{.Load=.14,.Tap=true});
    UE_LOG(LogTemp,Display,TEXT("Athlete timing: early %.1f %.2f, centre %.1f %.2f, late %.1f %.2f, reflex %.1f %s, hold %s"),
        Before.Raw,Early.Quality,Clean.Raw,OnTime.Quality,After.Raw,Late.Quality,Block.Pace,Name(Reflex.Motion.Plan.Form),*Wait.Feedback);
    Expect(Clean.Hit && FMath::Abs(Clean.Raw)<5 && Before.Raw< -120 && After.Raw>120 &&
        Early.Quality+.08<OnTime.Quality && Late.Quality+.08<OnTime.Quality,TEXT("manual timing"));
    Expect(!Wait.Hit && !Wait.Feedback.IsEmpty(),TEXT("manual release required"));
    Expect(Block.Hit && Reflex.Motion.Plan.Form==StrokeForm::Block && Block.Pace<Clean.Pace,TEXT("reflex block"));
    Practice Change=Feed;
    Expect(Change.Press(Stroke::Flat) && Change.Press(Stroke::Slice),TEXT("change the grip"));
    while (Change.ContactIn()>.17 && Change.Holding) Change.Tick({});
    Expect(!Change.Press(Stroke::Topspin) && Change.Holding && Change.Return==Stroke::Slice,TEXT("commitment"));
    Expect(Power.Motion.Recover(Power,1.,Left,false).Y>-.5,TEXT("old aim"));
    Power.Motion.Recover(Power,1.,Right,false);
    Expect(Power.Motion.Recover(Power,.96,{},false).Y>.9,TEXT("first recovery step"));
    return Passed;
}

bool RouteChecks(const AthleteBank& Bank)
{
    bool Passed=true;
    for (int Side : {-1,1})
    {
        Practice Read=Player(Bank);
        Read.Player.Y=-135*Side;
        const FVector Run(0,Side,0);
        Read.Receive({.Depth=880,.Width=283.*Side,.Height=143,.Pace=2910,.Spin=192});
        Practice Wrong=Read, Stand=Read;
        Read.Velocity=440*Run;
        Wrong.Velocity=-Read.Velocity;
        for (auto* G : {&Read,&Wrong})
        {
            for (int I=0;I<37;++I) G->Tick(Run);
        }
        Passed&=Wrong.TurnPlant.Active() && Wrong.Motion.Reversing && !Read.TurnPlant.Active();
        const auto Good=ReturnBall(Read,{.Aim=Run,.Load=2});
        const auto Bad=ReturnBall(Wrong,{.Aim=Run,.Load=2});
        const auto Static=ReturnBall(Stand,{.Load=2});
        UE_LOG(LogTemp,Display,TEXT("Athlete routes: %d read %s %.0f cm/s %.2f, wrong %s %.0f cm/s %.2f, stationary %s %.1f cm"),
            Side,*Good.Outcome,Read.SpeedAtHit,Read.Motion.Plan.Demand,*Bad.Outcome,Wrong.SpeedAtHit,
            Wrong.Motion.Plan.Demand,*Static.Outcome,FVector::Dist2D(Stand.Player,Stand.LoadPosition));
        Passed&=Good.Hit && Read.Side==Side && Read.Motion.Plan.Valid() && Read.Motion.Plan.Pressure>.25 && Read.SpeedAtHit>120;
        Passed&=Wrong.Motion.Plan.Demand>Read.Motion.Plan.Demand+.18 && (!Bad.Hit || Wrong.Quality+.12<Read.Quality);
        Passed&=!Static.Hit && FVector::Dist2D(Stand.Player,Stand.LoadPosition)<=Stand.Help().Steps+3;
    }
    if (!Passed) UE_LOG(LogTemp,Error,TEXT("Athlete routes failed"));
    return Passed;
}

bool OpeningChecks(const AthleteBank& Bank)
{
    Rally Match;
    Practice P=Player(Bank);
    P.Settings.Help=ShotAssists::Profile(0);
    Match.Start(P);
    ShotBuffer Buffer, EarlyHold;
    ShotInput Input, Held;
    Held.Held=1<<int(Stroke::Flat);
    Input.Pressed=int(Stroke::Slice);
    Buffer.Advance(Input,P.State);
    int Open=0;
    bool Split=false;
    for (int I=1;I<=120;++I)
    {
        Input.Pressed=I==80 ? int(Stroke::Topspin) : -1;
        Held.Pressed=I==1 ? int(Stroke::Flat) : -1;
        EarlyHold.Advance(Held,P.State);
        Buffer.Advance(Input,P.State);
        if (I==64 && Buffer.Button>=0) return false;
        if (P.State==Phase::Incoming)
        {
            Practice Drive=P;
            if (!Held.Apply(Drive) || !Drive.Holding || Drive.Return!=Stroke::Flat || EarlyHold.Button>=0) return false;
            Held.Pressed=INDEX_NONE;
            EarlyHold.Advance(Held,Phase::Outgoing);
            EarlyHold.Advance(Held,Phase::Incoming);
            if (Held.Pressed>=0 || !Input.Apply(P)) return false;
            break;
        }
        const auto E=Match.Tick(P,{},false);
        if (E==Event::Feed) ++Open;
        if (P.Motion.Action==Footwork::Split) Split=true;
    }
    UE_LOG(LogTemp,Display,TEXT("Athlete opening: %d feed, %d hits, split %d, buffered %d, contact %.3f cm"),Open,Match.Hits,int(Split),
        int(P.Committed),FVector::Dist(Match.Opponent.Contact,Match.Opponent.B.P));
    return Open==1 && Split && !Match.Hits && P.Committed && P.Controlled && P.Return==Stroke::Topspin &&
        Buffer.Button<0 && FVector::Dist(Match.Opponent.Contact,Match.Opponent.B.P)<.1 && P.FirstBounce>0;
}

bool ConditionsChecks(const AthleteBank& Bank)
{
    int Samples=0;
    for (int Surface : {0,1,2})
    for (int Air : {0,1,2,3})
    for (int Movement : {0,1,2})
    {
        auto P=Player(Bank);
        P.Settings.Values[int(Setting::Surface)]=Surface;
        P.Settings.Values[int(Setting::Air)]=Air;
        P.Settings.Values[int(Setting::Movement)]=Movement;
        Rally Game;
        const int Combination=Surface*12+Air*3+Movement;
        Game.Random.Initialize(79023+4*Combination);
        for (int I=0;I<16;++I)
        {
            Game.Played=I;
            Game.Start(P);
            const auto& CPU=Game.Opponent;
            Event Result=Event::None;
            for (int J=0;J<150 && Result==Event::None;++J) Result=Game.Tick(P,{},true);
            const bool Land=P.FirstBounce && P.HitFrame>P.FirstBounce &&
                P.Path[P.FirstBounce].X<0 && P.Path[P.FirstBounce].X>=-Baseline-BallRadius &&
                FMath::Abs(P.Path[P.FirstBounce].Y)<=Sideline+BallRadius;
            if (Result!=Event::Feed || !Land || FVector::Dist(CPU.B.P,CPU.Contact)>.1 ||
                !(CPU.B.Court.Wind+P.B.Court.Wind).IsNearlyZero() || !P.B.Court.Wind.Equals(Conditions::From(P.Settings).Wind))
            {
                UE_LOG(LogTemp,Error,TEXT("Invalid opening on %s, %s, %s, feed %d, bounce %d at %s, contact %d"),
                    P.Settings.Value(Setting::Surface),P.Settings.Value(Setting::Air),P.Settings.Value(Setting::Movement),I,
                    P.FirstBounce,*P.Path[P.FirstBounce].ToString(),P.HitFrame);
                return false;
            }
            ++Samples;
        }
    }
    UE_LOG(LogTemp,Display,TEXT("Athlete conditions: %d playable feeds"),Samples);
    return true;
}

enum class Strategy { Mixed, Centre, Angles, Early };

int PlayerRallies(const AthleteBank& Bank,Strategy Choice,FString& Outcomes)
{
    Rally Game;
    Game.Random.Initialize(4096);
    Practice P=Player(Bank);
    P.Settings.Help=ShotAssists::Profile(0);
    Game.Start(P);
    int Balls=0, Shots=0, Runs=0, Transfers=0;
    int Kind=0, Wins=0, Faults=0;
    const bool Mixed=Choice==Strategy::Mixed;
    bool Loading=false;
    FVector Aim{};
    ShotBuffer Buffered;
    for (int Frame=0;Game.Played<30 && Frame<30*60*100;++Frame)
    {
        ShotInput Input;
        if (P.State==Phase::Incoming && P.HitFrame)
        {
            const FVector Gap=P.Setup-P.Player;
            if (!Loading && P.Frame>=56)
            {
                Input.Stick=Gap.GetSafeNormal2D();
                if (Gap.Size2D()<95 || P.ContactIn()<.74)
                {
                    constexpr Stroke Choices[]={Stroke::Topspin,Stroke::Flat,Stroke::Topspin,Stroke::Slice,Stroke::Topspin,Stroke::Lob};
                    Kind=int(Choices[Balls%UE_ARRAY_COUNT(Choices)]);
                    Aim=FVector(.22,(Balls%3==1 ? .86 : -.75),0);
                    if (!Mixed)
                    {
                        Kind=int(Stroke::Flat);
                        const double Across=Game.Opponent.Player.Y>0 ? 1. : -1.;
                        Aim=FVector(.13,Choice==Strategy::Centre ? 0. : Across*.94,0);
                    }
                    Input.Pressed=Kind;
                    Loading=true;
                    ++Balls;
                }
            }
            if (Loading)
            {
                const bool Tap=Mixed && Balls%4==0;
                const bool Hold=Mixed && Balls%3==0;
                if (Input.Pressed<0 && (P.Holding || P.ContactIn()>.18)) Input.Stick=Aim;
                const double Cue=Choice==Strategy::Early ? .211 : .012;
                if (!Tap && (Hold || P.ReleaseIn>Cue)) Input.Held=1<<Kind;
            }
        }
        else Loading=false;
        for (int Tick=0;Tick<4;++Tick)
        {
            Buffered.Advance(Input,P.State);
            if (P.State==Phase::Incoming) Input.Apply(P);
            Input.Pressed=INDEX_NONE;
            const int Before=Game.Played;
            const Event E=Game.Tick(P,Input.Stick,false);
            if (Before!=Game.Played)
            {
                const bool Won=P.Feedback.StartsWith(TEXT("Your point"));
                if (FParse::Param(FCommandLine::Get(),TEXT("ShotDetails")))
                {
                    const auto& CPU=Game.Opponent;
                    const auto& Hitter=Game.FarReceiving ? CPU : P;
                    UE_LOG(LogTemp,Log,TEXT("PointDetail %d %d %d %d %d %d %d %d %d %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f %s [%s]"),
                        int(Choice),P.FeedNumber,Game.Hits,int(Won),int(Game.FarReceiving),int(Hitter.Return),Hitter.Side,Hitter.Motion.Plan.Shot,
                        int(Hitter.Motion.Plan.Form),Hitter.Motion.Plan.Demand,Hitter.Motion.Arc.Error,Hitter.Motion.Arc.SpeedError,
                        Hitter.Contact.X,Hitter.Contact.Y,Hitter.Contact.Z,Hitter.Motion.Plan.PredictedReach.X,Hitter.Motion.Plan.PredictedReach.Y,
                        Hitter.Contact.X-Hitter.Player.X,Hitter.Contact.Y-Hitter.Player.Y,Hitter.Velocity.X,Hitter.Velocity.Y,
                        Hitter.Racket.Offset,*P.Feedback,*CPU.MissReason);
                }
                Wins+=Won;
                Faults+=!Won && Game.FarReceiving;
            }
            if (E!=Event::Hit || !Game.FarReceiving) continue;
            if (!Outcomes.IsEmpty())
            {
                ShotReview Review;
                Review.Measure(P);
                Outcomes+=FString::Printf(TEXT("%d,%d,%d,%d,%d,%.1f,%.1f,%.1f,%.1f,%.1f,%.2f,%.2f,%.1f,%.1f,%.1f,%.1f,%.1f,%s\n"),
                    int(Choice),P.FeedNumber,Game.Hits,int(P.Return),P.Side,P.Contact.X,P.Contact.Y,P.Contact.Z,P.SpeedAtHit,P.Pace,
                    P.Charge,P.Balance,Game.Opponent.Player.Y,Game.Opponent.Velocity.Y,Review.Net,Review.Landing.X,Review.Landing.Y,*Review.Outcome);
            }
            ++Shots;
            Runs+=P.SpeedAtHit>170.;
            Transfers+=!P.Controlled && P.Charge>.5;
        }
    }
    UE_LOG(LogTemp,Display,TEXT("Athlete player %d: %d points, %d of %d inputs returned, %d moving, %d charged, longest %d, %d won, %d faults"),
        int(Choice),Game.Played,Shots,Balls,Runs,Transfers,Game.Longest,Wins,Faults);
    if (Game.Played!=30 || !Shots || !Transfers) return -1;
    if (Mixed && (4*Shots<3*Balls || Shots<45 || Runs<5 || Game.Longest<6)) return -1;
    return Wins;
}

bool Points(const AthleteBank& Bank,int Count,int Level,FString& Rows)
{
    Practice Near=Player(Bank);
    Rally Game;
    Game.Level=Level;
    Game.Random.Initialize(380119);
    Game.Start(Near);
    int Running=0, Hits=0, Forehands=0, Touch=0, Splits=0, Late=0;
    double Speed=0;
    int Shapes[4]{};
    int Styles[6]{};
    for (int I=0;Game.Played<Count && I<Count*240*180;++I)
    {
        const bool Far=Game.FarReceiving;
        auto& P=Far ? Game.Opponent : Near;
        const Event E=Game.Tick(Near,{},true);
        if (Near.Motion.Action==Footwork::Split && Near.Motion.StepTime==0.) ++Splits;
        if (E!=Event::Hit && E!=Event::Miss) continue;
        if (E==Event::Hit)
        {
            ++Hits;
            ++Shapes[int(P.Return)];
            ++Styles[int(P.Motion.Plan.Form)];
            Forehands+=int(P.Side>0);
            Running+=int(P.SpeedAtHit>214.);
            Speed+=P.SpeedAtHit;
            Touch+=int(P.Controlled);
            if (P.Racket.Normal.ContainsNaN() || P.B.V.ContainsNaN() || !P.Motion.Plan.Valid() ||
                P.SpeedAtHit>P.RunCap+1. || FVector::Dist(P.Contact,P.B.P)>.01) return false;
        }
        else ++Late;
        if (!Rows.IsEmpty())
        {
            const auto& M=P.Motion;
            ShotReview Report;
            Report.Measure(P);
            const FVector Gap=P.Contact-P.Player;
            Rows+=FString::Printf(TEXT("%d,%d,%d,%d,%d,%d,%s,%s,%.2f,%.2f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.2f,%.1f,%.1f,%.1f,%.1f,%.1f,%.2f,%.1f,%.1f,%.1f,%s,%s\n"),
                Level,Near.FeedNumber,Game.Hits,int(Far),int(P.Return),P.Side,Name(M.Plan.Form),*Game.Decision,
                M.Plan.Demand,M.Plan.Pressure,P.Player.X,P.Player.Y,P.Velocity.X,P.Velocity.Y,Gap.X,Gap.Y,
                Gap.Z,P.Pace,P.Quality,Report.Landing.X,Report.Landing.Y,Report.Net,Report.Spin,Report.Raw,
                P.Charge,M.Plan.Carry.Size2D(),FVector::Dist2D(P.Setup,P.Player),P.Racket.Offset,*Report.Outcome,
                E==Event::Hit ? *P.Feedback : *P.MissReason);
        }
    }
    UE_LOG(LogTemp,Display,TEXT("Athlete rallies %s: %d points, %d contacts (%.2f per point), longest %d, %.1f cm/s mean, %d running, %d touch, %d misses, %d splits"),
        Game.LevelName(),Game.Played,Hits,(double)Hits/Count,Game.Longest,Speed/FMath::Max(1,Hits),Running,Touch,Late,Splits);
    UE_LOG(LogTemp,Display,TEXT("Athlete strokes: %d FH / %d BH | %d topspin %d flat %d slice %d lob | %d blocks %d rally %d drives %d running %d stretch %d jammed"),
        Forehands,Hits-Forehands,Shapes[0],Shapes[1],Shapes[2],Shapes[3],Styles[0],Styles[1],Styles[2],Styles[3],Styles[4],Styles[5]);
    return Game.Played==Count && Game.Longest>=4 && Forehands>0 && Hits>Forehands && Splits>0;
}
}

bool CheckAthletes()
{
    AthleteBank Bank;
    if (!Bank.Load()) { UE_LOG(LogTemp,Error,TEXT("Athlete pack could not be read")); return false; }
    int Count=20;
    FParse::Value(FCommandLine::Get(),TEXT("AthletePoints="),Count);
    Count=FMath::Clamp(Count,1,1000);
    bool Good=ClockChecks();
    Good&=CourtMovement(Bank);
    Good&=OpeningChecks(Bank);
    Good&=ConditionsChecks(Bank);
    Good&=ControlChecks(Bank);
    Good&=RouteChecks(Bank);
    const bool Trace=FParse::Param(FCommandLine::Get(),TEXT("AthleteTrace"));
    const FString Folder=FPaths::ProjectSavedDir()/TEXT("Athlete");
    if (Trace && !IFileManager::Get().MakeDirectory(*Folder,true)) return false;
    FString Outcomes;
    if (Trace)
        Outcomes=TEXT("strategy,point,hit,type,wing,x,y,z,speed,pace,charge,balance,opponent,running,net,depth,width,outcome\n");
    Good&=PlayerRallies(Bank,Strategy::Mixed,Outcomes)>=0;
    const int Centre=PlayerRallies(Bank,Strategy::Centre,Outcomes);
    const int Angles=PlayerRallies(Bank,Strategy::Angles,Outcomes);
    const int Early=PlayerRallies(Bank,Strategy::Early,Outcomes);
    if (Trace) Good&=FFileHelper::SaveStringToFile(Outcomes,*(Folder/TEXT("inputs.csv")));
    if (Centre<0 || Early<0 || Angles<=Centre || Angles<=Early || Angles==30)
    {
        UE_LOG(LogTemp,Error,TEXT("Athlete placement and timing lost their effect or a repeated drive was unbeatable"));
        Good=false;
    }
    FString Rows;
    if (Trace)
        Rows=TEXT("level,point,hit,far,type,side,form,decision,demand,pressure,x,y,vx,vy,rx,ry,z,pace,quality,depth,width,net,spin,ms,charge,carry,gap,offset,outcome,feedback\n");
    for (int Level : {0,1}) Good&=Points(Bank,Count,Level,Rows);
    if (Trace) Good&=FFileHelper::SaveStringToFile(Rows,*(Folder/TEXT("points.csv")));
    if (Good) { UE_LOG(LogTemp,Display,TEXT("Athlete simulation passed")); }
    else { UE_LOG(LogTemp,Error,TEXT("Athlete simulation failed")); }
    return Good;
}
}
