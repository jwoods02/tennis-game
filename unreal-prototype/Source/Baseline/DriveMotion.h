#pragma once

#include "Practice.h"
#include "CourtSteps.h"

namespace Tennis
{
struct Pose;
struct CourtLibrary;

struct DriveMotion
{
    void Advance(const Practice& Player,const Practice& Other,int Point,bool AllowStep,bool Previous);
    void Apply(const Practice& Player,Pose& Body) const;
    FVector ContactGoal(const Practice& Player) const;

    double Frame=-60;
    int Wing=1;
    bool StepThrough=false, PreviousMotion=false;
    bool Athletic=false, Adaptive=false;
    const CourtLibrary* Footage=nullptr;
    StanceGuide Stance;
    double Stretch=0, Jam=0, Defend=0, Flat=0;
    double Height=100, Split=0, Power=0, Cut=0, Brush=0;
    FVector Center{};
    double Heading=0, Hips=0, Turn=0, Gaze=0;
    struct Shoe
    {
        FVector Floor{}, Start{}, Goal{};
        double Progress=1, Duration=0, Lift=0, Heel=0, Yaw=0, StartYaw=0, GoalYaw=0;
    } Shoes[2];
private:
    friend struct CourtSteps;
    CourtSteps Steps;
    int Feed=-1;
    double LastFrame=-60, Speed=0;
    FVector Plant{}, Landing{};
    FVector Planned{};
    bool Releasing=false;
    bool ReadContact=false, RunOut=false, SlicePlant=false;
    double BrakeLean=0;
    void ReadArrival(const Practice& Player);
    FVector ReachShift(const Practice& Player,FVector Target,FVector Nominal,double T) const;
    void StepFeet(const Practice& Player);
};
}
