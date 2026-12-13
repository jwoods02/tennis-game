#pragma once

#include "DriveMotion.h"

namespace Tennis
{
struct ArmTrajectory
{
    struct Joint
    {
        FVector Last{}, Velocity{};
        bool Valid=false;
        void Observe(FVector Position);
    };
    Joint Elbow[2], Wrist[2], Flexion[2];
    double PoseChange[6]{};
    void Advance(Pose& Body,const DriveMotion& Drive);
};
void FitGrippedArms(Pose& Body,const DriveMotion& Drive,ArmTrajectory& Path);
FVector ConstrainElbow(const Pose& Body,FVector Shoulder,FVector Wrist,FVector Pole,FVector Finger,FVector Palm,
    int Arm,FVector OtherElbow,FVector OtherWrist,FVector History,double Dt);
}
