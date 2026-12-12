#pragma once

#include "CoreMinimal.h"

namespace Tennis
{
constexpr double Step = 1.0 / 240;
constexpr double Windup = .155;
constexpr double Green = .078;
constexpr double Baseline = 1188.5;
constexpr double Sideline = 411.5;

enum class Phase { Free, Incoming, Outgoing, Result };
enum class Event { None, Bounce, Net, Hit, Miss };
bool CheckPractice();

struct Ball
{
    FVector P = FVector::ZeroVector;
    FVector V = FVector::ZeroVector;
    double Spin = 0;
    int Bounces = 0;
    static Ball Launch(FVector From, FVector To, double Speed, double Spin);
    Event Advance();
    double Arrival(double X, FVector& Contact) const;
};

struct Foot
{
    FVector At, Start, End;
    double Progress = 1, Yaw, StartYaw = 0, EndYaw = 0;
    explicit Foot(double Y) : At(-1250,Y,0), Start(At), End(At), Yaw(Y>0 ? 12 : -12) {}
};

struct Practice
{
    Phase State = Phase::Free;
    Ball B;
    FVector Player{-1250,0,0}, Velocity{}, Aim{}, Contact{-1200,100,100}, Landing{};
    Foot Feet[2] = {Foot(-33), Foot(33)};
    int NextFoot = 1;
    double Time = 0, Load = 0, Charge = 0, Swing = 1, ResultTime = 0;
    double ReleaseIn = 0, Error = 0, Grace = 0, Pace = 0, Duration = Windup;
    int In = 0, Attempts = 0;
    bool Holding = false, Automatic = false, Committed = false, Landed = false;
    FString Feedback;
    FVector Target() const;
    void Feed();
    void Toggle();
    void Press();
    void Release();
    Event Tick(FVector Stick);
    void Footwork();
    void Finish(const TCHAR* Message);
};
}
