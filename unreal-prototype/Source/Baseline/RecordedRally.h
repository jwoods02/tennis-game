#pragma once

#include "CoreMinimal.h"
#include "Practice.h"

class UProceduralMeshComponent;

namespace Tennis
{
// A rally where the athlete only ever plays court recordings. The game feeds each ball to where
// the next recorded stroke will be. The player times the swing and aims it.
class RecordedRally
{
public:
    bool Load();
    Event Advance(Practice& Game, bool Held, FVector Stick);
    void Draw(UProceduralMeshComponent& Athlete) const;
    FVector Root() const;
    FVector Strings() const;
    FString Title() const;
    TOptional<Ball> Tail;

private:
    struct Edge { int32 Out, Take, In, Stroke; };
    struct Stroke
    {
        int32 Frame, Side;
        FVector Contact;
        TArray<Edge> Next;
    };
    struct Take
    {
        float ShoePitch;
        int32 Count;
        TArray<int16> Joints, Path;
        TArray<Stroke> Strokes;
        FVector Where(double Cursor) const;
        int32 LeadIn() const;
        void Read(double Cursor, FVector Anchor, FVector* Out) const;
    };
    struct Play
    {
        int32 Take = 0;
        double Cursor = 0;
        FVector Anchor{};
    };
    struct Feed
    {
        Ball Flight;
        double LaunchAt;
        int32 HitFrame, Side;
    };

    void Aim(int32 From, int32 Index);
    void Plan(const Play& At, int32 Stroke, double Contact, const Conditions& Court);
    void Serve(Practice& Game);
    void Pin(Practice& Game) const;
    void Judge(Practice& Game, Event Bounce);
    float Sample(FVector* Joints) const;

    TArray<Take> Takes;
    Play Now, Before;
    TOptional<Edge> Pending;
    TOptional<Feed> Next;
    FRandomStream Random{20261214};
    double Clock = 0, Fade = 1;
    int32 Goal = 0, GoalTake = 0, HitFrame = 0, Side = 1;
    int32 Streak = 0, Best = 0;
    bool WasHeld = false, Landed = false;
};
}
