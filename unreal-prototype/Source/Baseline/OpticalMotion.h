#pragma once

#include "DriveMotion.h"
#include "Athlete.h"
#include "ArmControl.h"

namespace Tennis
{
struct OpticalFrame
{
    static constexpr int Size=25;
    FVector3f Markers[Size];

    FVector operator[](int Index) const { return FVector(Markers[Index]); }
    FQuat Racket(int Wing) const;
    FVector Strings() const;
};

struct StrokeCapture
{
    TArray<OpticalFrame> Samples;
    OpticalFrame Impact;
    int32 Player=0, Wing=1, Shot=0;
    float Hz=0, Strike=0;
    FVector Reach{}, Velocity{}, Approach{};
    double Stagger=0, PalmRoll[2]{}, Diagonal[2]{};

    OpticalFrame Sample(double Frame) const;
    void Describe();
};

struct StrokeLibrary
{
    TArray<StrokeCapture> Clips;
    bool Load();
    const StrokeCapture* Select(const DriveMotion& Drive,FVector Reach,FVector Run,Stroke Type,double Charge) const;
};

struct OpticalMotion
{
    const StrokeCapture* Clip=nullptr;
    bool Raw=false;
    double SourceFrame=0, Influence=0;
    int Point=-1;
    TOptional<Pose> Current;
    void Advance(const StrokeLibrary& Library,DriveMotion& Drive,const Practice& G,int Feed);
private:
    ArmTrajectory Path;
    void SampleTime(const StrokeLibrary& Library,DriveMotion& Drive,const Practice& G,int Feed);
    void Apply(const DriveMotion& Drive,const Practice& G,Pose& P) const;
    FVector Landing{}, Target{}, Run{};
    double PhaseWeight=0, Speed=1, Charge=0;
    Stroke Type=Stroke::Topspin;
    bool Read=false, Released=false, Anticipating=false;

    void Prepare(const StrokeLibrary& Library,const DriveMotion& Drive,const Practice& G);
};
}
