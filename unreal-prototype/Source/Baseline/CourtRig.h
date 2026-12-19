#pragma once

#include "PlayerSkin.h"
#include "ReferenceSkeleton.h"

namespace Tennis::PlayerSkin
{
constexpr double UpperLeg=42.572, LowerLeg=40.197, HipHeight=97.6847;

struct Joint
{
    FName Name;
    int Parent, Source;
    FVector Rest;
};

struct Rig
{
    TArray<Joint> Joints;
    int Map[BoneCount]{};
    int Racket=INDEX_NONE;

    explicit Rig(bool WithRacket=false)
    {
        Joints.Add({TEXT("root"),-1,-1,FVector::ZeroVector});
        auto Add=[&](FString Name,int Parent,int Source,V Rest)
        {
            Map[Source]=Joints.Add({FName(*Name),Parent,Source,Rest});
            return Map[Source];
        };
        int Hip=Add(TEXT("pelvis"),0,Pelvis,{});
        int Back=Add(TEXT("waist"),Hip,Waist,V(0,0,16.8));
        int Torso=Add(TEXT("chest"),Back,Chest,V(0,0,48));
        int Throat=Add(TEXT("neck"),Torso,Neck,V(0,0,58));
        Add(TEXT("head"),Throat,Head,V(0,0,70));
        for (int I=0;I<2;++I)
        {
            const int Base=SpineCount+I*LimbCount;
            const double Side=I ? 1. : -1.;
            auto LimbJoint=[&](const TCHAR* Name,int Parent,int Source,V Rest)
            {
                return Add(FString(Name)+(I ? TEXT("_r") : TEXT("_l")),Parent,Base+Source,Rest);
            };
            const V Shoulder(0,Side*20,48), Bend(0,Side*50.34,48);
            int Clavicle=LimbJoint(TEXT("collar"),Torso,Collar,Shoulder);
            LimbJoint(TEXT("yoke"),Clavicle,Yoke,Shoulder);
            int Upper=LimbJoint(TEXT("upperarm"),Clavicle,Biceps,Shoulder);
            LimbJoint(TEXT("elbow"),Upper,Elbow,Bend);
            int Lower=LimbJoint(TEXT("lowerarm"),Upper,Forearm,Bend);
            int Palm=LimbJoint(TEXT("hand"),Lower,Hand,V(0,Side*77.315,48));
            if (WithRacket)
            {
                for (int D=0;D<5;++D)
                {
                    const auto& K=Knuckles[D];
                    V Rest(K[0],Side*(77.315+K[1]),48+K[2]);
                    int Parent=Palm;
                    for (int J=0;J<3;++J)
                    {
                        Parent=LimbJoint(*FString::Printf(TEXT("finger_%d_%d"),D,J),Parent,Fingers+D*3+J,Rest);
                        if (J<2) Rest.Y+=Side*Length[D][J];
                    }
                }
                if (I) Racket=Joints.Add({TEXT("racket"),Palm,-1,V(0,85.815,48)});
            }
            else
                for (int J=Fingers;J<LimbCount;++J) Map[Base+J]=Palm;

            const V Top(.53,Side*9.01,-1.45), Mid=Top-V::UpVector*UpperLeg;
            LimbJoint(TEXT("socket"),Hip,Socket,Top);
            LimbJoint(TEXT("fold"),Hip,Fold,Top);
            int Leg=LimbJoint(TEXT("thigh"),Hip,Thigh,Top);
            LimbJoint(TEXT("knee"),Leg,Knee,Mid);
            int Shin=LimbJoint(TEXT("calf"),Leg,Calf,Mid);
            Map[Base+Toe]=LimbJoint(TEXT("foot"),Shin,Shoe,Mid-V::UpVector*LowerLeg);
        }
    }

    void LocalPose(const HumanPose& P,const FTransform& Handle,TArray<FTransform>& Local) const
    {
        Bone Bones[BoneCount];
        PoseBones(P,Bones);
        Local.SetNum(Joints.Num());
        Local[0]=FTransform(V(P.Hip.X,P.Hip.Y,0));
        for (int I=1;I<Joints.Num();++I)
        {
            const auto& J=Joints[I];
            if (J.Source<0) Local[I]=Handle;
            else
            {
                const auto& B=Bones[J.Source];
                const Q Rotation=FRotationMatrix::MakeFromXY(B.X,B.Y).ToQuat();
                Local[I]=FTransform(Rotation,B.Origin+Rotation.RotateVector(J.Rest));
            }
        }
        for (int I=Joints.Num()-1;I>0;--I)
            Local[I]=Local[I].GetRelativeTransform(Local[Joints[I].Parent]);
    }

    void Bind(FReferenceSkeleton& Ref) const
    {
        FReferenceSkeletonModifier Edit(Ref,nullptr);
        for (const auto& J : Joints)
        {
            V Local=J.Rest;
            if (J.Parent==0) Local.Z+=HipHeight;
            if (J.Parent>0) Local-=Joints[J.Parent].Rest;
            Edit.Add(FMeshBoneInfo(J.Name,J.Name.ToString(),J.Parent),FTransform(Local));
        }
    }
};
}
