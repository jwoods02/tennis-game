#pragma once

#include "CoreMinimal.h"
#include "ShotAssists.h"
#include "TennisAthlete.h"

namespace Tennis
{
constexpr double Step = 1.0 / 240;
constexpr double Windup = .155;
constexpr double Green = .078;
constexpr double ReleaseCenter = .75;
constexpr double FullLoad = .62;
constexpr double EarlyLimit = .24;
constexpr double PlantTime = .24;
constexpr double BackFence = 1900;
constexpr double SideFence = 1000;
constexpr double BackLimit = BackFence-125;
constexpr double ApexBand = .085;
constexpr double Baseline = 1188.5;
constexpr double Sideline = 411.5;
constexpr double BallRadius = 3.35, BallMass=.0577, BallInertia=.63;

enum class Phase { Free, Incoming, Outgoing, Result, Feeding };
enum class Event { None, Bounce, Net, Fence, Hit, Miss, Feed };

struct SwingIntent
{
    double Forward, Lift;
    static double SpacingError(FVector Reach,int Wing);
    static SwingIntent Plan(Stroke Type,double Power,double TimingError,double Balance,FVector Reach,int Wing);
};
enum class Setting { Surface, Air, Movement, Count };
struct MatchSettings
{
    ShotAssists Help;
    bool PlantTurns=false;
    const AthleteBank* Athletes=nullptr;
    int Values[int(Setting::Count)]{};
    int Get(Setting Key) const { return Values[int(Key)]; }
    void Change(Setting Key, int Delta);
    const TCHAR* Label(Setting Key) const;
    const TCHAR* Value(Setting Key) const;
};

// How hard a player can start, stop and run, and how much time the ball gives them.
struct Athletics
{
    double Top=640, Push=2180, Fade=1500, Brake=2250, Gather=1900, CarryEase=.66;
    double ReachSpeed=575, ReachDelay=.14, FeedLead=.58, FeedPace=465;
    static const Athletics& For(const MatchSettings& Config);
};

struct Conditions
{
    double Friction=.58, Restitution=.76, Traction=1, Density=1.20;
    FVector Wind{};
    static Conditions From(const MatchSettings& Config);
};
bool CheckStrokes();
bool CheckMovement();
bool CheckStress();

struct Ball
{
    FVector P = FVector::ZeroVector;
    FVector V = FVector::ZeroVector;
    FVector Spin{};
    Conditions Court;
    int Bounces = 0;
    static Ball Launch(FVector From, FVector To, double Speed, double Rotation, const Conditions& Court, double Sidespin=0);
    Event Advance(bool Boundaries=true);
    FVector Bounce{};
    double NetClearance = 0;
    void Fly(double Seconds);
};

struct RacketImpact
{
    FVector Centre{}, Normal{}, Velocity{}, Axis{};
    double Offset=0, Residual=0, IncomingPace=0, IncomingSpin=0;
    Ball Intended;
    static RacketImpact Solve(const Ball& Incoming,const Ball& Intended,int Side);
    bool Apply(Ball& Incoming) const;
};

// Where a feed lands and how it gets there. Depth and width are measured at the bounce, from the net and the centre line.
struct FeedShot
{
    double Depth=760, Width=0, Height=125, Pace=2080, Spin=42, From=0;
};

struct LateralPlant
{
    double Entry=0, Duration=0, Time=1, StopY=0;
    bool Active() const { return Time<.24; }
    int Side() const { return Entry>0 ? 1 : 0; }
    void Advance(double Position,double Before,double Wanted,double Brake,double& After);
};

struct Practice
{
    Phase State = Phase::Free;
    Ball B;
    MatchSettings Settings;
    Stroke Return = Stroke::Topspin;
    TArray<FVector> Path;
    int Frame=0, HitFrame=0, FirstBounce=0, ApexFrame=0, Side=1, FeedNumber=0;
    LateralPlant TurnPlant;
    TennisAthlete Motion;
    FVector Setup{}, LoadPosition{}, Approach{}, PreviousStick{};
    double Quality=0, Balance=1, SpeedAtHit=0, ContactHeight=0;
    double RunOut=0;
    FVector Player{-1250,0,0}, Velocity{}, Effort{}, Aim{}, Contact{-1200,100,100};
    FVector Destination{};
    double Time = 0, Charge = 0, Swing = 1, ResultTime = 0;
    double ReleaseIn = 0, Error = 0, Grace = 0, Pace = 0, Duration = Windup;
    bool Holding = false, Committed = false;
    SwingIntent Delivery{};
    RacketImpact Racket;
    bool Controlled=false;
    const StrokeHelp& Help() const { return Settings.Help.Shots[int(Return)]; }
    double TimingScale() const { return Assist ? .65+.007*Help().Timing : 1.; }
    double TimingResidual() const;
    void PlanRacket();
    void ForecastRacket();
    bool Assist=false, Rescued=false, Released=false;
    double AssistDistance=0, CarryDistance=0, RunCap=640;
    FVector ReadFrom{};
    bool Running=false;
    FString MissReason;
    FString Feedback;
    double ContactIn() const { return (HitFrame-Frame)*Step; }
    double ReleaseMark() const { return Released ? Error : -ReleaseIn; }
    double FromApex() const { return ApexFrame && HitFrame ? (HitFrame-ApexFrame)*Step : 0.; }
    const TCHAR* WindowName() const;
    double WindowScale() const;
    double GreenTime() const { return Green*WindowScale()*TimingScale(); }
    bool InGreen() const { return FMath::Abs(ReleaseMark())<GreenTime(); }
    bool ShowMark() const { return Released && (!Controlled || Settings.Athletes) &&
        (State==Phase::Incoming || (State==Phase::Outgoing && Swing-Duration<.695)); }
    bool ShowBar() const { return ShowMark() || (State==Phase::Incoming && HitFrame && FirstBounce); }
    double BlockWeight() const;
    FVector Target() const;
    const TCHAR* ReachIssue(FVector Reach) const;
    bool OutsideStrikeZone(FVector Reach) const { return ReachIssue(Reach)!=nullptr; }
    void Receive(const FeedShot& Shot);
    void Predict();
    void Plan();
    void Move(FVector Stick);
    Event Strike();
    bool Press(Stroke Type=Stroke::Topspin, FVector Direction={});
    FVector ProjectReach(FVector Direction={}) const;
    void Release();
    Event Tick(FVector Stick);
    void Finish(const TCHAR* Message);
};

struct Rally
{
    int ReadFrames=42;
    double LoadAt=.57;
    int Level=0;
    const TCHAR* LevelName() const { return Level==0 ? TEXT("Club") : TEXT("Competitive"); }
    Practice Opponent;
    int Points[2]{}, Games[2]{}, Hits=0, Played=0, Longest=0;
    bool FarReceiving=false, Started=false;
    double Restart=0, ReleaseAt=0;
    double WideDrives[2]{};
    FString Decision;
    void ChooseReturn(Practice& Receiver,const Practice& Sender);
    void OpenRally(Practice& Near);
    void SetFeed();
    Event PlayFeed(Practice& Near,FVector Stick,bool Demo);
    void PlayAthletes(Practice& Receiver,Practice& Sender,FVector& Stick,bool Demo,double Left);
    void Tactics(Practice& Receiver,const Practice& Sender);
    FVector Placement{};
    FRandomStream Random{491};
    void VaryOpening(Practice& Near);
    void ReadBall(Practice& Receiver);
    void Start(Practice& Near);
    Event Tick(Practice& Near,FVector Stick,bool Demo);
    void Award(int Winner);
    FString Score() const;
};
bool CheckRally();
bool CheckAthletes();
}
