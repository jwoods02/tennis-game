#pragma once

#include "Skin.h"

namespace Tennis::PlayerSkin
{
using V=FVector;
using Q=FQuat;

enum Spine { Pelvis, Waist, Chest, Neck, Head, SpineCount };
enum Limb { Collar, Yoke, Biceps, Elbow, Forearm, Hand, Socket, Fold, Thigh, Knee, Calf, Shoe, Toe,
    Fingers, LimbCount=Fingers+3*5 };
constexpr int BoneCount=SpineCount+2*LimbCount;
constexpr double Knuckles[][3]={{3.77,11.77,-.62},{1.2,12.27,.15},{-1.2,11.91,-.15},
    {-3.22,10.9,-.62},{3.02,4.62,-2.08}};
constexpr double Length[][2]={{4.29,3.39},{4.64,3.65},{4.43,3.47},{3.57,2.95},{3.86,4.06}};

struct Weights
{
    uint8 A, B;
    uint16 Blend;
};

struct Asset
{
    TArray<Weights> Groups;
    TArray<FVector4f> Bind;
    TArray<FColor> Kit[2];
    TArray<int32> Indices;

    bool Load();
};

struct Bone
{
    V Origin, X, Y, Z;

    void Place(V Rest,V Point,Q Rotation)
    {
        Origin=Point-Rotation.RotateVector(Rest);
        X=Rotation.GetAxisX();
        Y=Rotation.GetAxisY();
        Z=Rotation.GetAxisZ();
    }

    void Mix(const Bone& A,const Bone& B,double T)
    {
        Origin=FMath::Lerp(A.Origin,B.Origin,T);
        X=FMath::Lerp(A.X,B.X,T);
        Y=FMath::Lerp(A.Y,B.Y,T);
        Z=FMath::Lerp(A.Z,B.Z,T);
    }
};

void PoseBones(const HumanPose& P,Bone* Bones);
}
