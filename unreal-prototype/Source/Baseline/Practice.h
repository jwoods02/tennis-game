#pragma once

#include "CoreMinimal.h"

namespace Tennis
{
constexpr double Step = 1.0 / 240;
constexpr double Windup = .155;
constexpr double Green = .078;
constexpr double ReleaseCenter = .75;
constexpr double AdjustmentLimit = 56;
constexpr double AdjustmentWindow = .38;
constexpr double PlantTime = .24;
constexpr double SetTime = .25;
constexpr double FootStride = 46;
constexpr double FootReach = 52;
constexpr double Baseline = 1188.5;
constexpr double Sideline = 411.5;
constexpr double BallRadius = 3.35;

enum class Phase { Free, Incoming, Outgoing, Result };
enum class Event { None, Bounce, Net, Hit, Miss };
enum class Stroke { Topspin, Flat, Slice, Loop };

struct SwingIntent
{
    double Forward, Lift;
    static SwingIntent Plan(Stroke Type,double Power,double TimingError,double Balance,FVector Reach,int Wing);
};
enum class Gait { Set, Adjust, Shuffle, Cross, Plant };
enum class Setting { Placement, Depth, Spin, Pace, Flight, Surface, Air, Return, Count };
struct Machine
{
    int Values[int(Setting::Count)] = {0,0,0,0,0,0,0,0};
    int Get(Setting Key) const { return Values[int(Key)]; }
    void Change(Setting Key, int Delta);
    const TCHAR* Label(Setting Key) const;
    const TCHAR* Value(Setting Key) const;
};

struct Conditions
{
    double Friction=.58, Restitution=.76, Traction=1, Density=1.20;
    FVector Wind{};
    static Conditions From(const Machine& Config);
};
bool CheckPractice();
bool CheckMovement();
bool CheckStress();

struct Ball
{
    FVector P = FVector::ZeroVector;
    FVector V = FVector::ZeroVector;
    FVector Spin{};
    Conditions Court;
    int Bounces = 0;
    static Ball Launch(FVector From, FVector To, double Speed, double Rotation, const Conditions& Court);
    Event Advance();
    FVector Bounce{};
    double NetClearance = 0;
    void Fly(double Seconds);
};

struct Foot
{
    FVector At, Start, End;
    double Progress = 1, Yaw, StartYaw = 0, EndYaw = 0, SwingSeconds=.15;
    explicit Foot(double Y) : At(-1250,Y,0), Start(At), End(At), Yaw(Y>0 ? 12 : -12) {}
};

struct Practice
{
    Phase State = Phase::Free;
    Ball B;
    Machine Settings;
    FRandomStream Random{182};
    Stroke Return = Stroke::Topspin;
    Gait Movement = Gait::Set;
    TArray<FVector> Path;
    int Frame=0, HitFrame=0, FirstBounce=0, Side=1, FeedNumber=0;
    FVector Setup{}, Carry{}, PreviousStick{};
    double Balance=1, ImpactBalance=1, SpeedAtHit=0, ContactHeight=0;
    bool IgnoreStick=false, Chase=false;
    double StepIn=1;
    double Anticipation=0, RunOut=0;
    FVector Player{-1250,0,0}, Velocity{}, Effort{}, Aim{}, Contact{-1200,100,100}, Landing{};
    FVector Destination{};
    Foot Feet[2] = {Foot(-33), Foot(33)};
    int NextFoot = 1;
    double Time = 0, Load = 0, Charge = 0, Swing = 1, ResultTime = 0;
    double ReleaseIn = 0, Error = 0, Grace = 0, Pace = 0, Duration = Windup;
    int In = 0, Attempts = 0;
    bool Holding = false, Automatic = false, Committed = false, Landed = false;
    bool Rallying=false, ModelStroke=false;
    SwingIntent Delivery{};
    bool Assist=false, Rescued=false, Released=false;
    double AssistDistance=0, CarryDistance=0, RunCap=640;
    FVector ReadFrom{}, UnassistedVelocity{};
    FString MissReason;
    FString Feedback;
    double ContactIn() const { return (HitFrame-Frame)*Step; }
    double ReleaseMark() const { return Released ? Error : -ReleaseIn; }
    bool InGreen() const { return FMath::Abs(ReleaseMark())<Green; }
    bool ShowMark() const { return Released && (State==Phase::Incoming || Swing<.85); }
    bool ShowBar() const { return ShowMark() || (State==Phase::Incoming && HitFrame && FirstBounce); }
    FVector Target() const;
    bool OutsideStrikeZone(FVector Reach) const;
    void Feed();
    void Predict();
    void Plan();
    void PlanRally();
    void Move(FVector Stick);
    Event Strike();
    void Toggle();
    void Press();
    void Release();
    Event Tick(FVector Stick);
    void Footwork();
    void Finish(const TCHAR* Message);
};

struct Rally
{
    bool Mixed=false;
    bool CourtPace=false;
    int ReadFrames=42;
    double LoadAt=.57;
    int Level=0;
    const TCHAR* LevelName() const { return Level==0 ? TEXT("Club") : TEXT("Competitive"); }
    Practice Opponent;
    int Points[2]{}, Games[2]{}, Hits=0, Played=0, Longest=0;
    bool FarReceiving=false, Started=false;
    double Restart=0, ReleaseAt=0;
    FString Decision;
    void ChooseReturn(Practice& Receiver,const Practice& Sender);
    FVector Placement{};
    FRandomStream Random{491};
    void MixOpening(Practice& Near);
    void ReadBall(Practice& Receiver);
    void Start(Practice& Near);
    Event Tick(Practice& Near,FVector Stick,bool Demo);
    void Award(int Winner);
    FString Score() const;
};
bool CheckRally();
}
