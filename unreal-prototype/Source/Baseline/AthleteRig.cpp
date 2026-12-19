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
        if (Part==Pelvis)
        {
            const double Weight=(1.-Shot)*FMath::Exp(-Delta*42.);
            Target.SetLocation(FMath::Lerp(Target.GetLocation(),Last.GetLocation(),Weight));
        }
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

namespace
{
using namespace PlayerSkin;
double LengthAt(double Flexion)
{
    return FMath::Sqrt(UpperLeg*UpperLeg+LowerLeg*LowerLeg+2.*UpperLeg*LowerLeg*FMath::Cos(Flexion));
}

double BendAt(double Distance)
{
    return FMath::Acos(FMath::Clamp((Distance*Distance-UpperLeg*UpperLeg-LowerLeg*LowerLeg)/(2.*UpperLeg*LowerLeg),-1.,1.));
}

FVector TurnBend(FVector From,FVector To,FVector Axis,double MaxTurn)
{
    const double Angle=FMath::Atan2(Axis|(From^To),From|To);
    return FQuat(Axis,FMath::Clamp(Angle,-MaxTurn,MaxTurn)).RotateVector(From);
}
}

AthleteRig::Contact AthleteRig::Track(const Skeleton& Rig,TArray<FTransform>& Bones,int Side,bool Supporting)
{
    using namespace PlayerSkin;
    const int Base=SpineCount+Side*LimbCount;
    auto& Boot=Bones[Rig.Map[Base+PlayerSkin::Shoe]];
    const auto Hip=Bones[Rig.Map[Base+Thigh]].GetLocation();
    auto& State=Feet[Side];
    const double Brace=Side==Outside ? Load : 0.;
    if (Brace>0.)
    {
        auto Flat=Boot.Rotator();
        Flat.Pitch=FMath::Min(Flat.Pitch,0.);
        Boot.SetRotation(FQuat::Slerp(Boot.GetRotation(),Flat.Quaternion(),Brace));
    }

    Contact Sole;
    Sole.Toe=Boot.TransformVector(FVector(15,0,-13.4657));
    Sole.Floor=-FMath::Min(Sole.Toe.Z,Boot.TransformVector(FVector(-6,0,-13.4657)).Z);
    const auto Raw=Boot.GetLocation()+Position+Sole.Toe;
    const double Height=Boot.GetLocation().Z-Sole.Floor;
    const double SpeedLimit=FMath::Lerp(103.,285.,FMath::SmoothStep(55.,520.,Speed));
    const bool First=State.Previous.IsNearlyZero();
    const double Travel=First ? 0. : FVector::Dist2D(Raw,State.Previous)/Delta;
    State.Previous=Raw;
    const FVector Standing=State.Fixed-Position-Sole.Toe;
    const double Distance=FVector::Dist(Hip,FVector(Standing.X,Standing.Y,Sole.Floor));
    const double Separation=FVector::Dist2D(Raw,State.Fixed);
    State.Release=FMath::Max(0.,State.Release-Delta);
    State.Bearing=State.Planted ? State.Bearing+Delta : 0.;
    const bool PushOff=Height>5. || Travel>SpeedLimit*1.8 || Separation>17.;
    if (State.Planted && ((PushOff && State.Bearing>.073) || Separation>29. ||
        Distance>LengthAt(.24) || Brace>0.))
    {
        State.Planted=false;
        State.Release=.085;
    }
    const bool Settle=Supporting && Height<4.+FMath::Min(7.,490.5*Flight*Flight);
    if (!State.Planted && State.Release==0. && ((Height<3. && Travel<SpeedLimit) || Settle) && Brace==0.)
    {
        const FVector Pin=First ? Raw : State.ToePosition;
        const auto Floor=Pin-Position-Sole.Toe;
        if (FVector::Dist(Hip,FVector(Floor.X,Floor.Y,Sole.Floor))<LengthAt(.21)+3. &&
            FVector::Dist2D(Pin,Raw)<21.)
        {
            State.Planted=true;
            State.Fixed=Pin;
        }
    }
    const double Clearance=State.Planted ? 0. : 6.*FMath::SmoothStep(124.,515.,Travel);
    State.Air+=(Clearance-State.Air)*(1.-FMath::Exp(-Delta*32.));
    FVector Target=State.Planted ? State.Fixed : Raw;
    Target=FMath::Lerp(Target,Anchor,Brace);
    Sole.Weight=State.Planted ? 1. : Brace;
    const double Lift=FMath::Max(State.Air,Height*FMath::SmoothStep(1.,5.,Height))*(1.-Sole.Weight);
    if (!First)
    {
        const FVector Gap=Target-State.ToePosition;
        const double Swing=FMath::SmoothStep(1.1,5.4,FMath::Max(Lift,State.ToePosition.Z));
        const double Free=FMath::Max(Swing,FMath::SmoothStep(.02,.78,Brace));
        const double MaxTravel=FMath::Lerp(42.,780.+Speed*.72,Free)*Delta;
        const FVector Advance=Gap.GetClampedToMaxSize2D(MaxTravel);
        Target=State.ToePosition+Advance;
        Sole.Clearance=FMath::SmoothStep(69.,169.,Advance.Size2D()/Delta)*4.5;
    }
    Sole.Goal=Target-Position-Sole.Toe;
    Sole.Goal.Z=Sole.Floor+FMath::Max(Lift,Sole.Clearance);
    // Near extension an ankle target alone can flip a knee in one frame.
    const double Limit=First ? PI : Delta*FMath::Lerp(12.,14.,FMath::SmoothStep(60.,420.,Speed));
    Sole.Shortest=LengthAt(FMath::Min(2.45,State.Flexion+Limit));
    Sole.Longest=LengthAt(FMath::Max(.17,State.Flexion-Limit));
    return Sole;
}

void AthleteRig::PlaceFoot(const Skeleton& Rig,TArray<FTransform>& Bones,int Side,const Contact& Sole)
{
    using namespace PlayerSkin;
    auto& State=Feet[Side];
    const int Base=SpineCount+Side*LimbCount;
    const int Hip=Rig.Map[Base+Thigh], Shin=Rig.Map[Base+Calf], Foot=Rig.Map[Base+PlayerSkin::Shoe];
    auto& Boot=Bones[Foot];
    const auto Top=Bones[Hip].GetLocation();
    FVector Span=Sole.Goal-Top;
    const double Reach=FMath::Clamp(Span.Size(),Sole.Shortest,Sole.Longest);
    if (Reach<Span.Size())
    {
        const double Holding=FMath::SmoothStep(0.,6.,Sole.Goal.Z-Sole.Floor);
        Span=FMath::Lerp(Span.GetClampedToMaxSize2D(.90*Reach),Span.GetSafeNormal()*Reach,Holding);
        Span.Z=-FMath::Sqrt(FMath::Max(0.,Reach*Reach-Span.SizeSquared2D()));
    }
    else if (Reach>Span.Size())
    {
        Span.Z=FMath::Max(Sole.Floor+Sole.Clearance-Top.Z,
            -FMath::Sqrt(FMath::Max(0.,Reach*Reach-Span.SizeSquared2D())));
    }
    FVector Axis=Span.GetSafeNormal();
    const double Vertical=FMath::Clamp((Sole.Floor+Sole.Clearance-Top.Z)/Reach,-1.,1.);
    if (Axis.Z<Vertical)
    {
        const auto Direction=Axis.GetSafeNormal2D(UE_SMALL_NUMBER,Boot.GetRotation().GetAxisX().GetSafeNormal2D());
        Axis=Direction*FMath::Sqrt(1.-Vertical*Vertical)+FVector::UpVector*Vertical;
    }
    State.Flexion=BendAt(Reach);
    const FVector Ankle=Top+Axis*Reach;
    const auto RawAxis=(Boot.GetLocation()-Top).GetSafeNormal();
    const auto Pole=Bones[Shin].GetLocation();
    const auto RawBend=FVector::VectorPlaneProject(Pole-Top,RawAxis);
    const auto Transport=FQuat::FindBetweenNormals(RawAxis,Axis);
    const auto Forward=FVector::VectorPlaneProject(Boot.GetRotation().GetAxisX(),Axis).GetSafeNormal();
    auto Bend=Transport.RotateVector(RawBend).GetSafeNormal(UE_SMALL_NUMBER,Forward);
    if (!State.Axis.IsNearlyZero())
    {
        const auto Last=FQuat::FindBetweenNormals(State.Axis,Axis).RotateVector(State.Bend);
        const double Confidence=FMath::SmoothStep(1.,7.,RawBend.Size());
        Bend=TurnBend(Last,Bend,Axis,Delta*(4.+Confidence*9.));
    }
    State.Axis=Axis;
    State.Bend=Bend;
    const double Along=(Reach*Reach+UpperLeg*UpperLeg-LowerLeg*LowerLeg)/(2.*Reach);
    const double Out=FMath::Sqrt(FMath::Max(0.,UpperLeg*UpperLeg-Along*Along));
    const FVector KneePoint=Top+Axis*Along+Bend*Out;
    auto Align=[&](int Index,FVector From,FVector To)
    {
        auto& Link=Bones[Index];
        Link.SetRotation((FQuat::FindBetweenVectors(From,To)*Link.GetRotation()).GetNormalized());
    };
    Align(Hip,Pole-Top,KneePoint-Top);
    Align(Shin,Boot.GetLocation()-Pole,Ankle-KneePoint);
    Bones[Shin].SetLocation(KneePoint);
    auto& Patella=Bones[Rig.Map[Base+Knee]];
    Patella.SetLocation(KneePoint);
    Patella.SetRotation(FQuat::Slerp(Bones[Hip].GetRotation(),Bones[Shin].GetRotation(),.5));
    Bones[Rig.Map[Base+Fold]].SetRotation(FQuat::Slerp(Bones[Rig.Map[Pelvis]].GetRotation(),Bones[Hip].GetRotation(),.5));
    Boot.SetLocation(Ankle);
    State.ToePosition=Ankle+Position+Sole.Toe;
}

void AthleteRig::Fit(const Skeleton& Rig,TArray<FTransform>& Bones)
{
    using namespace PlayerSkin;
    Follow(Rig,Bones);
    double Best=BIG_NUMBER;
    int Supporting=INDEX_NONE;
    for (int I : {0,1})
    {
        const auto& Boot=Bones[Rig.Map[SpineCount+I*LimbCount+PlayerSkin::Shoe]];
        const FVector Toe=Boot.TransformPosition(FVector(15,0,-13.4657))+Position;
        const double Floor=FMath::Min(Toe.Z,Boot.TransformPosition(FVector(-6,0,-13.4657)).Z);
        const double Pace=FVector::Dist2D(Toe,Feet[I].Previous)/Delta;
        const double Cost=Floor+.009*Pace+(Feet[I].Planted ? -5. : Feet[I].Release*100.);
        if (Cost>=Best) continue;
        Best=Cost;
        Supporting=I;
    }
    const Contact Targets[]={Track(Rig,Bones,0,Supporting==0),Track(Rig,Bones,1,Supporting==1)};
    double Lower=0., Lift=0., Clearance=BIG_NUMBER;
    for (int I : {0,1})
    {
        const auto& Sole=Targets[I];
        const auto Hip=Bones[Rig.Map[SpineCount+I*LimbCount+Thigh]].GetLocation();
        const double Squared=FVector::DistSquared2D(Hip,Sole.Goal);
        const double High=FMath::Sqrt(FMath::Max(0.,Sole.Longest*Sole.Longest-Squared));
        const double Low=FMath::Sqrt(FMath::Max(0.,Sole.Shortest*Sole.Shortest-Squared));
        const double Weight=FMath::Max(Sole.Weight,1.-FMath::SmoothStep(.5,5.,Sole.Goal.Z-Sole.Floor));
        Lower=FMath::Max(Lower,(Hip.Z-Sole.Goal.Z-High)*Weight);
        Lift=FMath::Max(Lift,Sole.Floor+Sole.Clearance+Low-Hip.Z);
        Clearance=FMath::Min(Clearance,Sole.Goal.Z-Sole.Floor);
    }
    const double Fall=490.5*FMath::Square(FMath::Max(0.,Flight-.045));
    const double Desired=FMath::Clamp(Lift>0. ? -Lift : Lower+FMath::Min(Clearance,Fall),-6.,10.);
    Drop+=FMath::Clamp(Desired-Drop,-Delta*145.,Delta*120.);
    const double Travel=Drop*(1.-Shot);
    for (int I=1;I<Bones.Num();++I) Bones[I].AddToTranslation(-FVector::UpVector*Travel);
    double Lowest=BIG_NUMBER;
    for (int I : {0,1})
    {
        PlaceFoot(Rig,Bones,I,Targets[I]);
        const auto& Boot=Bones[Rig.Map[SpineCount+I*LimbCount+PlayerSkin::Shoe]];
        Lowest=FMath::Min(Lowest,Boot.GetLocation().Z-Targets[I].Floor);
    }
    Flight=Lowest>3. ? Flight+Delta : 0.;
}
}
