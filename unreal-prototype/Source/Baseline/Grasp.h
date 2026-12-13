#pragma once

#include "CoreMinimal.h"
#include "Athlete.h"

namespace Tennis
{
inline void GuideSupport(Pose& P)
{
    if (P.SupportGrip>=1.) return;

    const FVector Across=P.Face^P.Axis;
    const FVector Cradle=P.Hands[1]+P.Axis*21.3+P.Face*8.+Across*1.8;
    const double Grip=P.SupportGrip;
    const double Distance=FVector::Dist(P.Hands[0],P.Hands[1]+P.Axis*16.);
    // Ease the free hand toward the throat without accelerating the last few centimetres of reach.
    const double Gap=FMath::Max(0.,Distance-7.);
    const double Reach=(1.-FMath::SmoothStep(26.,50.,Distance))/(1.+FMath::Square(Gap/9.));
    const double Catch=1.-FMath::SmoothStep(7.,32.-8.*Grip,Distance);
    const double Close=FMath::Lerp(Reach,Catch,FMath::SmoothStep(0.,.36,Grip));
    const FVector Dorsal=FQuat(P.Axis,FMath::DegreesToRadians(P.TopRoll-90.)).RotateVector(P.Face);
    // Peel away from the handle before sliding up to the throat.
    const FVector Guide=FMath::Lerp(Cradle,P.Hands[1]+P.Axis*9.5,FMath::SmoothStep(.04,.94,Grip))
        + (Dorsal*10.-Across*8.8-P.Face*7.3)*(Grip*(1.-Grip));
    P.Hands[0]=FMath::Lerp(P.Hands[0],Guide,Close);
}

inline void Grasp(FVector (&Knuckle)[5][3],FVector (&Tip)[5],FVector Wrist,FVector Palm,FVector Axis,double Grip,int Hand,
                  FVector Handle,FVector Face)
{
    using V=FVector;
    if (!Axis.Normalize()) return;
    const double Side=Hand ? 1. : -1.;
    const V Across=Knuckle[0][0]-Knuckle[3][0];
    const V Forward=(Knuckle[1][0]+Knuckle[2][0])*.5-Wrist;
    const V Dorsal=(Across^Forward).GetSafeNormal()*Side;
    const double Close=FMath::Lerp(Grip,FMath::SmoothStep(0.,1.,Grip),.25);

    const double Cradle=1.-FMath::SmoothStep(4.,20.,V::Dist(Palm,Handle+Axis*18.));
    const V Ahead=Forward.GetSafeNormal();
    const V Radial=(Ahead^Dorsal)*Side;
    // Curl around a palm-relative axis until the hand seats on the handle.
    const double Seat=Hand ? 1. : FMath::SmoothStep(.45,.98,Grip);
    const V WrapAxis=FMath::Lerp(Radial*.96+Ahead*.28,Axis,Seat).GetSafeNormal();
    const V WrapSide=(Dorsal^WrapAxis).GetSafeNormal()*Side;
    if (WrapSide.IsNearlyZero()) return;
    const V WrapBack=(WrapAxis^WrapSide)*Side;
    const V Center=Hand ? Palm : FMath::Lerp(Wrist+Radial*.80+Ahead*10.35-Dorsal*2.65,Handle+Axis*9.5,Seat);
    const double Supporting=1.-FMath::SmoothStep(0.,.36,Grip);
    auto Resting=[&](int Digit,int Joint)
    {
        // Cumulative bend and spread in the palm plane, from free balance to supporting the throat.
        constexpr double Free[][4]={{12,29,36,8},{18,42,54,2},{22,51,65,-3},{27,59,78,-8},{28,39,53,0}};
        constexpr double Ready[][4]={{20,52,77,-27},{22,56,80,-26},{26,63,85,-28},{30,73,94,-32},{42,50,31,0}};
        constexpr double Approach[][4]={{28,56,68,11},{10,35,49,5},{24,56,73,-6},{34,65,82,-9},{42,50,31,0}};
        constexpr double ThumbFree[]={40,24,9}, ThumbReady[]={8,-15,-18};
        auto Blend=[&](int Column)
        {
            const double Near=FMath::Lerp(Approach[Digit][Column],Ready[Digit][Column],Supporting);
            return FMath::Lerp(Free[Digit][Column],Near,Cradle);
        };
        const double Curl=FMath::DegreesToRadians(Blend(Joint));
        const double Spread=FMath::DegreesToRadians(Digit==4 ? FMath::Lerp(ThumbFree[Joint],ThumbReady[Joint],Cradle) : Blend(3));
        return Radial*FMath::Sin(Spread)+(Ahead*FMath::Cos(Curl)-Dorsal*FMath::Sin(Curl))*FMath::Cos(Spread);
    };

    const V Fork=Handle+Axis*17.;
    const V Split=(Face^Axis).GetSafeNormal()*7.;
    const V Beam=Axis*(Racquet::PalmToCenter-14.5-17.);
    const double Yield=1.-FMath::SmoothStep(.7,1.,Grip);
    auto ClearHandle=[&](V (&Joint)[3],V& Last,int Digit)
    {
        V Move=V::ZeroVector;
        double Weight=0.;
        auto Push=[&](V Point,V Base,V Span,double Radius)
        {
            const V Local=Point-Base;
            const V Offset=Local-Span*FMath::Clamp((Local|Span)/Span.SizeSquared(),0.,1.);
            const double Depth=Radius+1.18-Offset.Size();
            if (Depth<=0.) return;
            const V Lever=Point-Joint[0];
            const V Origin=Joint[0]-Base;
            const V Root=Origin-Span*FMath::Clamp((Origin|Span)/Span.SizeSquared(),0.,1.);
            constexpr double Splay[]={0.,0.,.4,-.8,0.};
            const V Normal=Offset+Root*.06+Dorsal*(Digit==4 ? .15 : .31)+Radial*Splay[Digit];
            const V Torque=Lever^(Normal/FMath::Sqrt(Normal.SizeSquared()+.8));
            const double W=FMath::SmoothStep(0.,1.5,Depth);
            Move+=Torque*(Depth*W/(Torque.SizeSquared()+1.6));
            Weight+=W;
        };
        V* Points[4]={Joint,Joint+1,Joint+2,&Last};
        for (int J=0;J<3;++J)
        {
            for (double T : {.5,1.})
            {
                const V P=FMath::Lerp(*Points[J],*Points[J+1],T);
                Push(P,Handle-Axis*Racquet::ButtToPalm,Axis*(14.+Racquet::ButtToPalm),1.76);
                Push(P,Handle+Axis*14.,Axis*3.,1.36);
                Push(P,Fork,Beam+Split,Racquet::BeamRadius);
                Push(P,Fork,Beam-Split,Racquet::BeamRadius);
            }
        }

        for (int N : {Digit-1,Digit+1})
        {
            if (N<0 || N>=4 || Digit==4) continue;
            for (int J=1;J<=3;++J)
            {
                const V Point=*Points[J];
                V Neighbor=Tip[N];
                for (int K=1;K<3;++K)
                    if (V::DistSquared(Point,Knuckle[N][K])<V::DistSquared(Point,Neighbor))
                        Neighbor=Knuckle[N][K];
                const V Delta=Point-Neighbor;
                const double Depth=(J<3 ? 2.1 : 2.2)-Delta.Size();
                if (Depth<=0.) continue;
                const V Apart=(Delta+Radial*(N>Digit ? .5 : -.5)).GetSafeNormal();
                const V Twist=(Point-Joint[0])^Apart;
                Move+=Twist*(1.5*Depth/(Twist.SizeSquared()+1.6));
                Weight+=1.5;
            }
        }
        if (Weight<=0.) return false;
        // A single knuckle rotation preserves the curl and length of all three finger links.
        Move-=Dorsal*((Move|Dorsal)*.27);
        if (Move.IsNearlyZero()) return false;
        const double Angle=FMath::Min(.14,Move.Size()*1.3*Yield/FMath::Max(1.,Weight));
        const FQuat Correction(Move.GetSafeNormal(),Angle);
        for (int J=1;J<4;++J)
        {
            V& Point=*Points[J];
            Point=Joint[0]+Correction.RotateVector(Point-Joint[0]);
        }
        return true;
    };

    // Targets in cm along and around the handle. The thumb opposes the fingertips on the outer layer.
    struct Contact { double Along, Radius, Degrees; };
    constexpr Contact Wrap[5][3]={
        {{5.5,4.,46},{4.9,3.,106},{4.36,2.8,158}},
        {{2.9,3.5,104},{2.4,3.,170},{1.5,2.85,225}},
        {{.3,3.07,124},{-.15,2.68,190},{-.75,2.67,239}},
        {{-2.2,2.82,124},{-2.55,2.78,179},{-3.05,2.69,230}},
        {{1.1,5.05,-112},{2.2,5.42,-163},{4.14,3.96,-192}}
    };
    for (int Digit=0;Digit<5;++Digit)
    {
        auto& Joint=Knuckle[Digit];
        const V Links[]={Joint[1]-Joint[0],Joint[2]-Joint[1],Tip[Digit]-Joint[2]};
        V Closed=Joint[0];
        for (int J=0;J<3;++J)
        {
            const V Link=Close<1. ? Resting(Digit,J)*Links[J].Size() : Links[J];
            V& End=J<2 ? Joint[J+1] : Tip[Digit];
            V Direction=Link;
            if (Close>0.)
            {
                const auto& C=Wrap[Digit][J];
                const double Angle=FMath::DegreesToRadians(C.Degrees);
                const V Aim=Center+WrapAxis*C.Along+(WrapSide*FMath::Sin(Angle)+WrapBack*FMath::Cos(Angle))*C.Radius;
                const V Unit=(Aim-Closed).GetSafeNormal();
                if (!Unit.IsNearlyZero() && !Link.IsNearlyZero())
                {
                    Closed+=Unit*Link.Size();
                    if (Close>=1.) Direction=Unit*Link.Size();
                    else
                    {
                        const auto Rotation=FQuat::FindBetweenNormals(Link.GetSafeNormal(),Unit);
                        Direction=FQuat::Slerp(FQuat::Identity,Rotation,Close).RotateVector(Link);
                    }
                }
                else Closed+=Link;
            }
            End=Joint[J]+Direction;
        }
    }
    if (!Hand && Yield>0.)
    {
        for (int Pass=0;Pass<6;++Pass)
        {
            bool Moved=false;
            for (int D=0;D<5;++D)
                if (V::DistSquared(Knuckle[D][0],Fork)<36.*36.) Moved|=ClearHandle(Knuckle[D],Tip[D],D);
            if (!Moved) break;
        }
    }
}
}
