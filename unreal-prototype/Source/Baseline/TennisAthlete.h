#pragma once

#include "CoreMinimal.h"
#include "ShotAssists.h"

namespace Tennis
{
struct Practice;
struct RacketImpact;
enum class Event;

struct AthleteLimits
{
    double Speed=602, Drive=1910, Brake=1810, Turn=1610;
    static AthleteLimits For(int Preset);
};
enum class MotionKind : uint8 { Drive, Cut, Turn, Split, Stride, Gather };
enum class Footwork : uint8 { Ready, Launch, Shuffle, Crossover, Sprint, Retreat, Stop, Reverse, Split, Approach, Load, Strike, Land, Recover };
enum class StrokeForm : uint8 { Block, Rally, Drive, Running, Stretch, Crowded };

const TCHAR* Name(Footwork StepType);
const TCHAR* Name(StrokeForm Style);

struct AthleteFrame
{
    int16 Points[21][3], Axis[3], Normal[3], Pace[2];
    FVector Joint(int I) const;
    FVector Velocity() const { return FVector(Pace[0],Pace[1],0); }
    FQuat Racket() const;
    int Support() const;
};

struct MotionClip
{
    static constexpr int Hz=100, Center=72, Count=2*Center+1;
    MotionKind Kind{};
    int8 Side=0;
    uint8 Player=0, Trial=0;
    uint32 SourceFrame=0;
    AthleteFrame Frames[Count];
    FVector2f Track[Count];
    FVector Palm{}, Shaft{}, Entry{}, Exit{}, Carry{}, Strings{}, StrikeSpeed{};
    double Release=0, Effort=0, Plant=0, QualityCost=0;
    int Foot=0;

    const AthleteFrame& At(double Time) const;
    FQuat Sample(double Time,FVector* Markers) const;
    FVector Position(double Time) const;
    FVector Velocity(double Time) const;
    void Index();
    FString Source() const;
};

struct AthleteBank
{
    TArray<MotionClip> Clips;
    TArray<int> Strokes[2], Turns[2], Splits, Strides, Gathers;
    bool Load();
};

struct HumanPose;
struct Pose;
FVector CarryAxis(FVector Right,double Speed);
void CarryRacket(HumanPose& Body,Pose& Grip,double Speed);

struct StrokePlan
{
    int Shot=INDEX_NONE;
    StrokeForm Form=StrokeForm::Rally;
    FVector Target{}, Carry{}, PredictedReach{};
    double Lead=0, Exit=0, Rate=1, PathScale=1;
    double Load=0, Demand=0, Pressure=0, Cost=0;
    bool Valid() const { return Shot!=INDEX_NONE; }
    FVector Path(const AthleteBank& Bank,double Phase) const;
    FVector Pace(const AthleteBank& Bank,double Phase) const;
};

struct SwingPath
{
    FQuat RacketTurn=FQuat::Identity;
    FVector Spine{}, Arm{}, Shift{}, Drive{}, Sweep{}, Whip{};
    double Lead=0., Error=0., SpeedError=0.;
    void Fit(const StrokePlan& Plan,const MotionClip& Clip,double Preparation,FVector Root,FVector Velocity,
        RacketImpact& Racket);
    void Apply(double Time,HumanPose& Body,FQuat& Shaft) const;
};

struct TennisAthlete
{
    Footwork Action=Footwork::Ready;
    StrokePlan Plan;
    SwingPath Arc;
    int Support=3, Pivot=INDEX_NONE, Split=INDEX_NONE, Preview=INDEX_NONE;
    double FeetPhase=0, Moving=0, StepTime=0, SplitTime=1, TurnRate=1;
    double Hips=0, Shoulders=0, Load=0, Momentum=0;
    double SplitCooldown=0, TurnScale=1, ShotLead=.275, Held=0, RecoveryTime=0;
    FVector Recovery{}, LastIntent{}, FirstStep{};
    bool Reversing=false, Forecast=false;
    FVector LastAim{}, Direction{};
    bool AimHeld=false;

    void Move(Practice& Game,FVector Stick);
    void FindWindow(Practice& Game);
    void Intercept(Practice& Game,FVector Stick);
    bool Prepare(Practice& Game,Stroke Type,FVector Stick);
    void Commit(Practice& Game);
    Event Advance(Practice& Game,FVector Stick);
    FVector Target(const Practice& Game) const;
    void StrikePath(Practice& Game) const;
    const TCHAR* ReachIssue(const Practice& Game,FVector Reach) const;
    void ReadOpponent(Practice& Game,double Left);
    double PhaseTime(const Practice& Game) const;
    FVector ApproachVelocity(const Practice& Game,double Remaining) const;
    FVector Recover(Practice& Game,double Left,FVector Stick,bool Automatic);
    double StrokeWeight(const Practice& Game) const;
private:
    void Plant(Practice& Game,FVector Desired,FVector& Next,double Brake);
    void UpdateBody(Practice& Game,FVector Desired,FVector Before);
};
}
