#pragma once

#include "Practice.h"

namespace Tennis
{
struct Pose;

struct DriveMotion
{
    void Advance(const Practice& Player,const Practice& Other,int Point,bool AllowStep);
    void Apply(const Practice& Player,Pose& Body) const;

    double Frame=-60;
    int Wing=1;
    bool StepThrough=false;
    double Height=100, Split=0, Power=0, Cut=0, Brush=0;
    FVector Center{};
    double Heading=0, Hips=0, Turn=0, Gaze=0;
    struct Shoe
    {
        FVector Floor{}, Start{}, Goal{};
        double Progress=1, Duration=0, Lift=0, Heel=0, Yaw=0, StartYaw=0, GoalYaw=0;
    } Shoes[2];
private:
    int Feed=-1;
    double LastFrame=-60, Speed=0;
    FVector Plant{};
    void StepFeet(const Practice& Player);
};
}
