#pragma once

#include "CoreMinimal.h"

// Centimetres, seconds, and spin as angular velocity in rad/s.
namespace Tennis
{
constexpr double Step = 1.0 / 240;
constexpr double BallRadius = 3.35, BallMass = .0577, BallInertia = .63;

enum class Event { None, Bounce, Net, Fence };

struct Conditions
{
    double Friction = .58, Restitution = .76, Traction = 1, Density = 1.20;
    FVector Wind{};
};

// A plain value: copy it and Advance the copy to forecast.
struct Ball
{
    FVector P = FVector::ZeroVector;
    FVector V = FVector::ZeroVector;
    FVector Spin{};
    Conditions Court;
    int Bounces = 0;
    FVector Bounce{};
    double NetClearance = 0;

    static Ball Launch(FVector From, FVector To, double Speed, double Rotation, const Conditions& Court, double Sidespin = 0);
    // One Step of flight, bounce, net and fences.
    Event Advance(bool Boundaries = true);
    void Fly(double Seconds);
};

// Where a feed lands and how it gets there. Depth and width are measured at the bounce, from the net and the centre line.
struct FeedShot
{
    double Depth = 760, Width = 0, Height = 125, Pace = 2080, Spin = 42, From = 0;
};
}
