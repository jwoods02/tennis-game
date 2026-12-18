#include "CourtFootwork.h"

namespace
{
using namespace Tennis;
FTransform Placement(const Practice& Body,int Foot)
{
    const double Side=Foot ? 1 : -1;
    const double Run=FMath::SmoothStep(75.,380.,Body.Velocity.Size2D());
    const double Across=Run*Body.Velocity.GetSafeNormal2D().Y;
    const double Yaw=Side*(14.-Run*8.)+Across*61.;
    const FVector Offset(-Side*(3.+Across*14.),Side*(32.-Run*21.),0);
    const FQuat Facing=FRotator(0,Yaw,0).Quaternion();
    return FTransform(Facing,Body.Player+Offset+Facing.RotateVector(FVector(15,0,0)));
}
}

void FCourtFootwork::Reset(const Practice& Body)
{
    Swing=Last=INDEX_NONE;
    Phase=Duration=Load=Facing=0;
    for (int I=0;I<2;++I) Foot[I]=Placement(Body,I);
}

void FCourtFootwork::Advance(const Practice& Body,FVector Input)
{
    const double Speed=Body.Velocity.Size2D();
    const double Turn=FMath::SmoothStep(40.,380.,FMath::Abs(Body.Velocity.Y))*FMath::Sign(Body.Velocity.Y);
    Facing=FMath::FInterpConstantTo(Facing,Turn*65.,Step,285.);
    const double Brake=FMath::Clamp(-(Body.Effort|Body.Velocity.GetSafeNormal2D())/1250.,0.,1.);
    Load=FMath::Lerp(Load,Brake,Step*(Brake>Load ? 14. : 7.));
    if (Swing==INDEX_NONE)
    {
        if (Speed<1 && Input.IsNearlyZero())
        {
            const double L=FVector::Dist(Foot[0].GetLocation(),Placement(Body,0).GetLocation());
            const double R=FVector::Dist(Foot[1].GetLocation(),Placement(Body,1).GetLocation());
            if (FMath::Max(L,R)<6) { Last=INDEX_NONE; return; }
            Swing=R>L ? 1 : 0;
        }
        else if (Load>.4 && FMath::Abs(Input.Y)>.6 && Speed<125)
        {
            if ((Input|Body.Velocity)<0) return;
            Swing=int(Input.Y>0);
            Last=INDEX_NONE;
        }
        else Swing=Last==INDEX_NONE ? int(Input.Y>=0) : 1-Last;
        Start=Foot[Swing];
        Duration=FMath::Lerp(.205,.158,FMath::SmoothStep(100.,490.,Speed));
        if (Last==INDEX_NONE) Duration=.154;
        Phase=0;
    }

    // Place the shoe under the predicted hip halfway through the next support.
    if (Phase<.65)
    {
        Practice Future=Body;
        const int Ticks=FMath::RoundToInt((Duration*(1.-Phase)+.061)/Step);
        for (int I=0;I<Ticks;++I) Future.Move(Input);
        FTransform Goal=Placement(Future,Swing);
        if (Phase==0) Landing=Goal;
        else
        {
            const double W=1.-FMath::SmoothStep(.28,.65,Phase);
            const auto Shift=(Goal.GetLocation()-Landing.GetLocation()).GetClampedToMaxSize(600.*Step*W);
            Landing.AddToTranslation(Shift);
            Landing.SetRotation(FQuat::Slerp(Landing.GetRotation(),Goal.GetRotation(),Step*14.*W));
        }
    }
    Phase=FMath::Min(1.,Phase+Step/Duration);
    const double Reach=FVector::Dist(Start.GetLocation(),Landing.GetLocation());
    const double Lift=FMath::Min(17.,Reach*.15);
    const double Arc=FMath::Square(FMath::Sin(PI*Phase));
    FTransform& Moving=Foot[Swing];
    Moving.Blend(Start,Landing,FMath::SmoothStep(0.,1.,Phase));
    Moving.AddToTranslation(FVector(0,0,Lift*Arc));
    if (Phase>=1.)
    {
        Moving=Landing;
        Last=Swing;
        Swing=INDEX_NONE;
    }
}

FCourtStance FCourtFootwork::Stance(const Practice& Body) const
{
    FCourtStance Result;
    Result.Load=Load;
    Result.Facing=Facing;
    Result.Run=FMath::SmoothStep(30.,350.,Body.Velocity.Size2D());
    Result.Bounce=FMath::Square(FMath::Sin(PI*Phase));
    Result.Lean=Body.Effort.GetClampedToMaxSize(1600.)/1600.;
    for (int I=0;I<2;++I)
    {
        const auto& Shoe=Foot[I];
        const FVector Back=Body.Player-Shoe.GetLocation();
        const double Roll=FMath::SmoothStep(7.,40.,Back|Body.Velocity.GetSafeNormal2D());
        const double Release=I==Swing ? FMath::Square(FMath::Sin(PI*Phase)) : 0.;
        const double Pitch=-28.*Roll*FMath::SmoothStep(90.,310.,Body.Velocity.Size2D())-12.*Release;
        const FQuat Angle=Shoe.GetRotation()*FRotator(Pitch,0,0).Quaternion();
        Result.Ankle[I]=FTransform(Angle,-Back-Angle.RotateVector(FVector(15,0,-13.4657)));
    }
    return Result;
}
