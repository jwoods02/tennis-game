#pragma once
#include "CoreMinimal.h"

namespace Tennis
{
struct HumanPose
{
    FVector Hip, Chest, Head, Shoulder[2], Elbow[2], Wrist[2], Knuckle[2][5][3], Tip[2][5], Thigh[2], Knee[2], Ankle[2];
    FQuat Pelvis, Torso, Look, Foot[2];
    bool ArticulatedHands = false;
    FVector HandDirection[2];
};

struct Surface;
struct Pose;

struct GrippingHand
{
    FQuat Rotation;
    FVector Wrist;
    GrippingHand(FVector Shoulder,FVector WristGuide,FVector Handle,FVector Axis,FVector Face,int Index);
};

bool LoadSkin();
FVector RecordedHandle(const HumanPose& Body,FVector Axis,double Support);
void HoldRecordedRacket(HumanPose& Body, Pose& Racket,bool FollowWrist=false);
void DrawSkin(Surface& Target, const HumanPose& Pose, bool Far);
}
