#include "Athlete.h"
#include "ContinuousCapture.h"
#include "Skin.h"

namespace Tennis
{
namespace
{
struct SwingSample
{
    HumanPose Body;
    FQuat Shaft;
    double Support;

    SwingSample(const MotionClip& Clip,double Time)
    {
        FVector Markers[21];
        Shaft=Clip.Sample(Time,Markers);
        Support=Clip.Side<0 && Clip.Kind==MotionKind::Drive ? 1. : 0.;
        Body=PoseFromJoints(Markers,-9.);
    }

    FVector Centre(const SwingPath& Path,double Time) const
    {
        auto P=Body;
        auto Q=Shaft;
        Path.Apply(Time,P,Q);
        return RecordedHandle(P,Q.GetAxisX(),Support)+Q.GetAxisX()*Racquet::PalmToCenter;
    }
};

// Damped least squares allocates corrections to the joints that have leverage in the requested direction.
template<int Count, class Evaluate>
void Steer(FVector Target,const Evaluate& Sample,double (&Values)[Count],const double (&Scales)[Count],double Damping)
{
    const FVector Current=Sample();
    const FVector Gap=Target-Current;
    FVector Columns[Count];
    FVector X(Damping,0,0),Y(0,Damping,0),Z(0,0,Damping);
    for (int I=0;I<Count;++I)
    {
        constexpr double Epsilon=.001;
        const double Previous=Values[I];
        Values[I]+=Scales[I]*Epsilon;
        const FVector Column=(Sample()-Current)/Epsilon;
        Values[I]=Previous;
        Columns[I]=Column;
        X+=Column*Column.X;
        Y+=Column*Column.Y;
        Z+=Column*Column.Z;
    }
    const FVector Correction=((Y^Z)*Gap.X+(Z^X)*Gap.Y+(X^Y)*Gap.Z)/(X|(Y^Z));
    for (int I=0;I<Count;++I) Values[I]+=Scales[I]*(Correction|Columns[I]);
}

FVector Triplet(const double* A)
{
    return FVector(A[0],A[1],A[2]);
}
}

void SwingPath::Apply(double Time,HumanPose& Body,FQuat& Shaft) const
{
    if (Lead<=0. || Time<=-Lead || Time>=.31) return;
    const double Weight=FMath::SmoothStep(-Lead,-Lead*.2,Time)*(1.-FMath::SmoothStep(.065,.31,Time));
    const double Offset=Time*Weight/FMath::Sqrt(1.+FMath::Square(Time/.038));
    const auto Turn=FQuat::MakeFromRotationVector(Spine*Weight+Drive*Offset);
    const auto Reach=FQuat::MakeFromRotationVector(Arm*Weight+Sweep*Offset);
    const auto Rotate=FQuat::MakeFromRotationVector(Whip*Offset);
    Shaft=(Rotate*FQuat::Slerp(FQuat::Identity,RacketTurn,Weight)*Shaft).GetNormalized();
    const FVector Hip=Body.Hip;
    Body.Hip+=Shift*Weight;
    Body.Torso=Turn*Body.Torso;
    Body.Chest=Body.Hip+Turn.RotateVector(Body.Chest-Hip);
    Body.Head=Body.Hip+Turn.RotateVector(Body.Head-Hip);
    for (int I : {0,1})
    {
        const auto Shoulder=Body.Shoulder[I];
        const FQuat Rotation=I ? Reach*Turn : Turn;
        Body.Shoulder[I]=Body.Hip+Turn.RotateVector(Shoulder-Hip);
        Body.Elbow[I]=Body.Shoulder[I]+Rotation.RotateVector(Body.Elbow[I]-Shoulder);
        Body.Wrist[I]=Body.Shoulder[I]+Rotation.RotateVector(Body.Wrist[I]-Shoulder);
        Body.HandDirection[I]=Rotation.RotateVector(Body.HandDirection[I]);
        Body.Thigh[I]+=Body.Hip-Hip;
    }
}

void SwingPath::Fit(const StrokePlan& Plan,const MotionClip& Clip,double Preparation,FVector Root,FVector Velocity,
    RacketImpact& Racket)
{
    *this={};
    Lead=FMath::Clamp(Preparation,.04,.30);
    const SwingSample Contact(Clip,0.);
    const auto Face=(Racket.Normal|Contact.Shaft.GetAxisY())>0. ? Racket.Normal : -Racket.Normal;
    const auto Align=FRotationMatrix::MakeFromXY(Racket.Axis,Face).ToQuat()*Contact.Shaft.Inverse();
    const auto Target=Racket.Centre-Root;
    const double Freedom=FMath::Lerp(.53,1.,FMath::SmoothStep(.06,.19,Lead));
    double Pose[7]{};
    const double Allowance[]={.11,.11,.13,.15,.15,.15,.29};
    auto Position=[&]()
    {
        Spine=Triplet(Pose).GetClampedToMaxSize(.24*Freedom);
        Arm=Triplet(Pose+3).GetClampedToMaxSize(.31*Freedom);
        RacketTurn=FQuat(Face,FMath::Clamp(Pose[6],-.48,.48)*Freedom)*Align;
        return Contact.Centre(*this,0.);
    };
    for (int I=0;I<4;++I) Steer(Target,Position,Pose,Allowance,5.);
    const FVector Need=Target-Position();
    Shift=Need.GetClampedToMaxSize(6.*Freedom);
    Racket.Centre=Root+Contact.Centre(*this,0.);
    Error=FVector::Dist(Racket.Centre,Root+Target);
    Racket.Axis=(RacketTurn*Contact.Shaft).GetAxisX();

    const SwingSample Before(Clip,-Step*Plan.Rate),After(Clip,Step*Plan.Rate);
    double Rates[9]{};
    const double Capacity[]={1.5,1.5,1.5,4.,4.,4.,14.,14.,14.};
    auto Speed=[&]()
    {
        Drive=Triplet(Rates).GetClampedToMaxSize(4.);
        Sweep=Triplet(Rates+3).GetClampedToMaxSize(9.);
        Whip=Triplet(Rates+6).GetClampedToMaxSize(23.);
        return Velocity+(After.Centre(*this,Step)-Before.Centre(*this,-Step))/(2.*Step);
    };
    for (int I=0;I<3;++I) Steer(Racket.Velocity,Speed,Rates,Capacity,900.);
    const auto Measured=Speed();
    SpeedError=FVector::Dist(Racket.Velocity,Measured);
    Racket.Velocity=Measured;
}
}
