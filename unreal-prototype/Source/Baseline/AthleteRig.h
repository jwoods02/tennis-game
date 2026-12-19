#pragma once

#include "CourtRig.h"

namespace Tennis
{
struct AthleteRig
{
    using Skeleton=PlayerSkin::Rig;
    bool Active=false;
    double Delta=0, Speed=0, Shot=0, Load=0, Carry=0;
    FVector Position{}, Anchor{};
    int Outside=0;

    void Reset();
    void Fit(const Skeleton& Rig,TArray<FTransform>& Bones);
private:
    struct Shoe
    {
        FVector Previous{}, Fixed{}, ToePosition{}, Axis{}, Bend{};
        double Air=0, Release=0, Flexion=0, Bearing=0;
        bool Planted=false;
    };
    struct Contact
    {
        FVector Goal{}, Toe{};
        double Floor=0, Weight=0, Shortest=0, Longest=0, Clearance=0;
    };
    Shoe Feet[2];
    double Flight=0., Drop=0.;
    TArray<FTransform> Previous;
    void Follow(const Skeleton& Rig,TArray<FTransform>& Bones);
    Contact Track(const Skeleton& Rig,TArray<FTransform>& Bones,int Side,bool Supporting);
    void PlaceFoot(const Skeleton& Rig,TArray<FTransform>& Bones,int Side,const Contact& Sole);
};
}
