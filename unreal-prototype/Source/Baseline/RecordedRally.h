#pragma once

#include "Athlete.h"
#include "Skin.h"

class UProceduralMeshComponent;

namespace Tennis
{
class RecordedRally
{
    static constexpr int32 Points = 21, Rate = 200;
    struct Frame
    {
        int16 Markers[Points][3], Shaft[3], Face[3], Pace[2];
        FVector Joint(int Index) const;
        FVector Velocity() const { return FVector(Pace[0], Pace[1], 0); }
        FQuat Racket() const;
    };
    struct Swing
    {
        int32 Center, Side;
        FVector Palm;
        bool Slice;
    };
    struct StepClip { int32 Start, End; };
    struct Passage
    {
        double Cursor = 0, Speed = 0, Age = 0, Blend = .18, LoadSide = 1;
        int32 End = 0, Shot = INDEX_NONE;
        FQuat Turn = FQuat::Identity, Fit = FQuat::Identity;
        FVector Shift{};
        bool FlipFace = false, LateMiss = false;
        int Pivot=INDEX_NONE;
        bool Split=false;
        bool Ready() const { return End==0; }
    };

public:
    struct Library
    {
        static constexpr int IndexHz=50, Stride=Rate/IndexHz;
        struct Candidate
        {
            int Start, End;
            FVector Near, Far, Left, Right, Hand;
            bool Sprint;
        };
        TArray<Candidate> Candidates;
        bool NativeGraph=false, AthleteGraph=false;
        int SprintStart=0;
        TArray<int> Turns[2], Splits;
        bool LoadRuns();
        bool Load();
        bool LoadPack(bool Slice);
        TArray<Frame> Frames;
        TArray<Swing> Swings;
        TArray<StepClip> Steps, Recoveries;
        float ShoePitch = 0;
    };

    explicit RecordedRally(const Library& Source) : Clips(&Source) {}
    void Advance(const Practice& Game, int32 Point, double OpponentIn=1);
    void Draw(UProceduralMeshComponent& Athlete, bool Far) const;
    const HumanPose& CurrentBody() const { return Body; }
    struct TimedAction
    {
        float Time=0, Weight=0, Contact=0, Carry=0;
        FVector Brace{}, Origin{};
    };
    TimedAction GraphAction() const;
    int PointNumber() const { return Feed; }
    struct TransitionPose { FVector Shoulders[2], Ankles[2], Palms[2]; };
    TOptional<TransitionPose> RenderedPose;
    Pose Grip;
    int Searches=0, Sprints=0, SplitSteps=0, Cuts=0;

private:
    double Distance(const Frame& Sample, const FQuat& Turn) const;
    Passage Run(FVector Velocity, bool Braking) const;
    Passage Landing(const Practice& Game,bool Split,double Time) const;
    void Support(const Practice& Game);
    Passage Chase(const Practice& Game);
    Passage Prepare(const Practice& Game, double PhaseTime) const;
    FQuat Stance(const Passage& Clip, FVector* Out) const;
    void Sample(const Practice& Game);
    void AdvanceAthlete(const Practice& Game,int32 Point);

    TOptional<TimedAction> AthleteAction;
    int Playing=INDEX_NONE;
    double BlendAge=0, StartAlpha=0;
    FQuat PreviousRacket=FQuat::Identity;
    FVector FromJoints[Points]{};
    double FromSupport=0;

    const Library* Clips;
    TArray<Passage> Active;
    double SearchIn = 0, TurnIn = 0;
    int32 Feed = -1;
    FVector Joints[Points]{};
    HumanPose Body{};
    struct Shoe
    {
        FVector Prev{}, Anchor{};
        bool Planted=false;
    };
    Shoe Feet[2];
    FVector Brace{};
    FVector AnkleSpeed[2]{};
    int Backhand=INDEX_NONE;
    double Gather=0;
    double LastPlant=1;
};
}
