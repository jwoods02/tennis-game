#include "AthleteRig.h"
#include "PlayerKinematics.h"
#include "Athlete.h"

namespace Tennis
{
void AthleteRig::Reset()
{
    Previous.Reset();
    Flight=Drop=0.;
    for (auto& Foot : Feet) Foot={};
}

void AthleteRig::Follow(const Skeleton& Rig,TArray<FTransform>& Bones)
{
    using namespace PlayerSkin;
    if (Previous.Num()!=Bones.Num()) { Previous=Bones; return; }
    // Preserve the link translations while damping discontinuities in component space.
    for (int I=Bones.Num()-1;I>0;--I)
        Bones[I]=Bones[I].GetRelativeTransform(Bones[Rig.Joints[I].Parent]);
    for (int I=1;I<Bones.Num();++I)
    {
        const auto& Joint=Rig.Joints[I];
        const int Part=Joint.Source;
        const int Limb=(Part-SpineCount)%LimbCount;
        const bool Leg=Part>=SpineCount && Limb>=Socket && Limb<Fingers;
        const bool Torso=Part>=0 && Part<SpineCount;
        const bool Grip=Part<0;
        auto& Target=Bones[I];
        Target=Target*Bones[Joint.Parent];
        if (Part>=SpineCount && Limb>=Fingers) continue;
        const auto& Last=Previous[I];
        auto From=Last.GetRotation();
        FQuat To=Target.GetRotation();
        if (Part==SpineCount+LimbCount+Hand && Shot<1.)
        {
            const auto& LocalGrip=Bones[Rig.Racket];
            const FVector InHand=LocalGrip.GetRotation().GetAxisX();
            const FVector Right=Bones[Rig.Map[Chest]].GetRotation().GetAxisY().GetSafeNormal2D();
            const FVector Forward=Right^FVector::UpVector;
            const FVector Axis=To.RotateVector(InHand);
            const auto Ready=FQuat::FindBetweenNormals(Axis,CarryAxis(Right,Speed));
            To=FQuat::Slerp(FQuat::Identity,Ready,Carry)*To;
            const FVector Palm=Target.GetLocation()+To.RotateVector(LocalGrip.GetLocation());
            const FVector HeadPosition=Bones[Rig.Map[Head]].GetLocation();
            const FVector Centre=Palm+To.RotateVector(InHand)*Racquet::PalmToCenter;
            const double Space=FMath::Max(0.,27.-((Centre-HeadPosition)|Forward));
            const double Near=1.-FMath::SmoothStep(23.,45.,FVector::Dist(Centre,HeadPosition));
            const FVector Out=(Centre-Palm+Forward*(Space*Near*(1.-Shot))).GetSafeNormal();
            To=FQuat::FindBetweenNormals(To.RotateVector(InHand),Out)*To;
        }
        if (Grip)
        {
            // The handle is rigid in the palm. Damp only the twist around its long axis.
            From=FQuat::FindBetweenNormals(From.GetAxisX(),To.GetAxisX())*From;
            const auto Reverse=To*FQuat(1.,0.,0.,0.);
            if (FMath::Abs(From|Reverse)>FMath::Abs(From|To)+.065) To=Reverse;
        }
        const double Angle=From.AngularDistance(To);
        const double Limit=Leg ? 19. : Torso ? 8.4 : Grip ? 11.5 : 15.;
        const double StepSize=FMath::Clamp(Limit*Delta/FMath::Max(.0001,Angle),0.,1.);
        const double Damping=1.-FMath::Exp(-Delta*(Leg ? 88. : Torso ? 55. : 52.));
        const double Blend=FMath::Lerp(FMath::Min(StepSize,Damping),1.,Shot);
        Target.SetRotation(FQuat::Slerp(From,To,Blend));
    }
    Previous=Bones;
}

void AthleteRig::PlaceFoot(const Skeleton& Rig,TArray<FTransform>& Bones,int Side)
{
    using namespace PlayerSkin;
    const int Base=SpineCount+Side*LimbCount;
    const int Hip=Rig.Map[Base+Thigh], Shin=Rig.Map[Base+Calf], Foot=Rig.Map[Base+PlayerSkin::Shoe];
    auto& Boot=Bones[Foot];
    auto& State=Feet[Side];
    const double Weight=Side==Outside ? Load : 0.;
    const bool Landing=Weight>State.Load;
    State.Load=Weight;
    if (Weight>0.)
    {
        auto Flat=Boot.Rotator();
        Flat.Pitch=FMath::Min(Flat.Pitch,0.);
        Boot.SetRotation(FQuat::Slerp(Boot.GetRotation(),Flat.Quaternion(),Weight));
    }
    const FVector Toe=Boot.TransformVector(FVector(15,0,-13.4657));
    const FVector Heel=Boot.TransformVector(FVector(-6,0,-13.4657));
    const double Floor=-FMath::Min(Toe.Z,Heel.Z);
    const double Height=Boot.GetLocation().Z-Floor;
    const FVector Raw=Boot.GetLocation()+Position+Toe;
    const double Travel=State.Previous.IsNearlyZero() ? 0. : FVector::Dist2D(Raw,State.Previous)/Delta;
    State.Previous=Raw;
    const double Slip=FVector::Dist2D(Raw,State.Fixed);
    const bool Bearing=ContactFoot==Side;
    const double LockSpeed=FMath::Lerp(135.,310.,FMath::SmoothStep(35.,525.,Speed));
    const double Range=(Bearing ? 6. : 0.)+FMath::Lerp(13.,21.,FMath::SmoothStep(80.,520.,Speed));
    const auto Top=Bones[Hip].GetLocation();
    const FVector FloorPoint=State.Fixed-Position-Toe;
    const double LegLength=FVector::Dist(Top,FVector(FloorPoint.X,FloorPoint.Y,Floor));
    State.Release=FMath::Max(0.,State.Release-Delta);
    if (State.Planted && (Height>5.5 || Slip>Range || (!Bearing && Travel>LockSpeed*2.15) ||
        LegLength>UpperLeg+LowerLeg+2. || Weight>.04))
    {
        State.Planted=false;
        State.Release=.07;
    }
    if (!State.Planted && State.Release<=0 && Height<3.35 && (Travel<LockSpeed || Bearing) && Weight==0.)
    {
        State.Planted=true;
        State.Fixed=Raw+State.Offset;
    }
    if (State.Planted) State.Offset=State.Fixed-Raw;
    else State.Offset*=FMath::Exp(-Delta*22.);
    const double Free=FMath::SmoothStep(125.,525.,Travel);
    const double Clearance=State.Planted ? 0. : FMath::Max(Free*(Bearing ? 3.3 : 6.4),State.Release*63.);
    State.Air=FMath::Lerp(State.Air,Clearance,1.-FMath::Exp(-Delta*(State.Planted ? 55. : 28.)));
    FVector Goal=Boot.GetLocation()+State.Offset;
    Goal.Z=Floor+FMath::Max(State.Air,Height*FMath::SmoothStep(1.,5.5,Height));
    Goal=FMath::Lerp(Goal,Anchor-Position-Toe,Weight);
    Goal.Z=FMath::Max(Floor,Goal.Z);
    if (!State.ToePosition.IsNearlyZero())
    {
        const FVector Wanted=Goal+Toe+Position;
        const FVector Advance=Wanted-State.ToePosition;
        const double ToPlant=Landing ? FMath::SmoothStep(6.,18.,Advance.Size2D()) : 0.;
        const double Lift=FMath::Max3(Goal.Z-Floor,State.ToePosition.Z,ToPlant*6.);
        const double Swing=FMath::SmoothStep(1.55,5.8,Lift);
        const double MaxSpeed=FMath::Lerp(46.,942.+Speed*.82,Swing);
        const FVector Move=Advance.GetClampedToMaxSize2D(MaxSpeed*Delta);
        Goal=State.ToePosition+Move-Position-Toe;
        const double Behind=FVector::Dist2D(Advance,Move);
        const double Airborne=FMath::SmoothStep(118.,540.,Move.Size2D()/Delta);
        if (Behind>4. && State.Release>0.) Goal.Z=FMath::Max(Goal.Z,Floor+4.2);
        Goal.Z=FMath::Max(Goal.Z,Floor+6.8*Airborne);
    }
    const auto Pole=Bones[Shin].GetLocation();
    const auto Leg=BendPoint(Top,Goal,Pole,UpperLeg,LowerLeg);
    auto Align=[&](int Index,FVector From,FVector To)
    {
        auto& Link=Bones[Index];
        Link.SetRotation((FQuat::FindBetweenVectors(From,To)*Link.GetRotation()).GetNormalized());
    };
    Align(Hip,Pole-Top,Leg.Key-Top);
    Align(Shin,Boot.GetLocation()-Pole,Leg.Value-Leg.Key);
    Bones[Shin].SetLocation(Leg.Key);
    Bones[Rig.Map[Base+Knee]].SetLocation(Leg.Key);
    Boot.SetLocation(Leg.Value);
    State.ToePosition=Leg.Value+Position+Toe;
}

void AthleteRig::Fit(const Skeleton& Rig,TArray<FTransform>& Bones)
{
    Follow(Rig,Bones);
    double Best=BIG_NUMBER, Clearance=BIG_NUMBER;
    int Closest=INDEX_NONE;
    for (int I : {0,1})
    {
        const auto& Boot=Bones[Rig.Map[PlayerSkin::SpineCount+I*PlayerSkin::LimbCount+PlayerSkin::Shoe]];
        const auto Raw=Boot.TransformPosition(FVector(15,0,-13.4657))+Position;
        const auto Heel=Boot.TransformPosition(FVector(-6,0,-13.4657));
        const double Height=FMath::Min(Raw.Z,Heel.Z);
        const auto& State=Feet[I];
        const double SpeedCost=FVector::Dist2D(Raw,State.Previous)*.006/Delta;
        const double Cost=Height+SpeedCost+(State.Planted ? -4. : State.Release*62.);
        if (Cost<Best)
        {
            Closest=I;
            Clearance=Height;
            Best=Cost;
        }
    }
    const double Descent=490.5*FMath::Square(FMath::Max(0.,Flight-.045));
    const double Lower=FMath::Clamp(Descent,0.,FMath::Clamp(Clearance,0.,10.));
    Drop+=FMath::Clamp(Lower-Drop,-Delta*85.,Delta*124.);
    const double Travel=Drop*(1.-Shot);
    for (int I=1;I<Bones.Num();++I) Bones[I].AddToTranslation(-FVector::UpVector*Travel);
    ContactFoot=Clearance-Travel<4. ? Closest : INDEX_NONE;
    double Lowest=BIG_NUMBER;
    for (int I : {0,1})
    {
        PlaceFoot(Rig,Bones,I);
        const auto& Foot=Bones[Rig.Map[PlayerSkin::SpineCount+I*PlayerSkin::LimbCount+PlayerSkin::Shoe]];
        Lowest=FMath::Min3(Lowest,Feet[I].ToePosition.Z,Foot.TransformPosition(FVector(-6,0,-13.4657)).Z);
    }
    Flight=Lowest>3. ? Flight+Delta : 0.;
}
}
