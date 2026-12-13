#pragma once

#include "Practice.h"
#include "CourtLibrary.h"

namespace Tennis
{
struct DriveMotion;
struct Pose;

struct StanceGuide
{
    FVector Offset{}, Feet[2]{};
    double Yaw[2]{}, Knee[2]{}, Turn=0, Height=0, Weight=0, Plant=0;
};

struct CourtSteps
{
    void Advance(DriveMotion& Drive,const Practice& G,double Read);
    void GuideKnees(Pose& P) const;
    void CarryRacket(Pose& P,double Frame) const;

private:
    void PlaceFeet(DriveMotion& Drive,const bool (&Moving)[2],bool Split);

    struct Leg
    {
        StepMatch Motion{};
        StepSample Now{};
        FVector Avoidance{}, Path{}, Placed{}, PathSpeed{}, Previous{};
        double Face=0, Turning=0;
        double Along=0;
        double TimeDown=.2, KneeYaw=0, ToeOff=0;
        bool Tracking=false;
    } Legs[2];
    FVector LastTravel{}, Pelvis{}, Velocity{}, Lean{}, Swing{};
    double Trunk=0, Shoulder=0, Toward=0;
    double Yaw=0, LastRead=0, SplitTime=1;
    int LastStep=-1;
    double ChaseTurn=0, Between=0, Reset=0;
    bool Ready=false, Released=false, Braced=false, Gathered=false;
};
}
