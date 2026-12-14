#include "Skin.h"
#include "AthleteSurface.h"
#include "Grasp.h"
#include "PlayerKinematics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"

namespace Tennis
{
namespace PlayerSkin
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

    bool Load()
    {
        const FString Path=FPaths::ProjectContentDir()/TEXT("Player/Athlete.skin");
        TArray<uint8> Bytes;
        if (!FFileHelper::LoadFileToArray(Bytes,*Path) || Bytes.Num()<16) return false;
        FMemoryReader Reader(Bytes);
        uint32 Magic=0, Count=0, Vertices=0, Corners=0;
        Reader << Magic << Count << Vertices << Corners;
        if (Magic!=0x314e4b53 || !Count || Count>65535 || !Vertices || Vertices>65535 ||
            !Corners || Corners%3 || 16+Count*4+Vertices*24+2LL*Corners!=Bytes.Num()) return false;
        Groups.SetNumUninitialized(Count);
        Reader.Serialize(Groups.GetData(),4*Count);
        for (const auto& Group : Groups)
            if (Group.A>=BoneCount || Group.B>=BoneCount) return false;
        Bind.SetNumUninitialized(Vertices);
        Reader.Serialize(Bind.GetData(),16*Vertices);
        for (const auto& Point : Bind)
            if (!(Point.W>=0 && Point.W<Count)) return false;
        for (auto& Colors : Kit)
        {
            Colors.SetNumUninitialized(Vertices);
            Reader.Serialize(Colors.GetData(),4*Vertices);
        }
        Indices.Reserve(Corners);
        for (uint32 I=0;I<Corners;++I)
        {
            uint16 Index=0;
            Reader << Index;
            if (Index>=Vertices) return false;
            Indices.Add(Index);
        }
        return true;
    }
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

void PoseBones(const HumanPose& P,Bone* Bones)
{
    const V Spine(0,0,48);
    Bones[Pelvis].Place(V::ZeroVector,P.Hip,P.Pelvis);
    Bones[Waist].Place(Spine*.35,FMath::Lerp(P.Hip,P.Chest,.35),Q::Slerp(P.Pelvis,P.Torso,.48));
    Bones[Chest].Place(Spine,P.Chest,P.Torso);
    Bones[Neck].Place(Spine+V(0,0,10),FMath::Lerp(P.Chest,P.Head,10./22),Q::Slerp(P.Torso,P.Look,.45));
    Bones[Head].Place(Spine+V(0,0,22),P.Head,P.Look);

    auto Swing=[](Q Start,V From,V To)
    {
        return Q::FindBetweenNormals(Start.RotateVector(From),To.GetSafeNormal())*Start;
    };
    for (int I=0;I<2;++I)
    {
        Bone* Arm=Bones+SpineCount+I*LimbCount;
        const double S=I ? 1. : -1.;
        const V Side(0,S,0), Down(0,0,-1);
        const V Shoulder=Spine+Side*20;
        const V Bend=Shoulder+Side*30.34;
        const V Wrist=Bend+Side*26.975;
        const Q Reach=P.Torso*Q::FindBetweenNormals(Side,V(.65,S*.72,-.53).GetSafeNormal());
        const Q Upper=Swing(Reach,Side,P.Elbow[I]-P.Shoulder[I]);
        const Q Lower=Swing(Upper,Side,P.Wrist[I]-P.Elbow[I]);
        Arm[Collar].Place(Shoulder,P.Shoulder[I],P.Torso);
        Arm[Yoke].Place(Shoulder,P.Shoulder[I],Q::Slerp(P.Torso,Upper,.51));
        Arm[Biceps].Place(Shoulder,P.Shoulder[I],Upper);
        Arm[Elbow].Place(Bend,P.Elbow[I],Q::Slerp(Upper,Lower,.5));
        Arm[Forearm].Place(Bend,P.Elbow[I],Lower);

        if (P.Recorded && !P.ArticulatedHands)
        {
            Arm[Hand].Place(Wrist,P.Wrist[I],Swing(Lower,Side,P.HandDirection[I]));
            for (int D=Fingers;D<LimbCount;++D) Arm[D]=Arm[Hand];
        }
        else
        {
            const auto& FingersAt=P.Knuckle[I];
            const V Across=FingersAt[0][0]-FingersAt[3][0];
            const V Palm=(FingersAt[1][0]+FingersAt[2][0])*.5-P.Wrist[I];
            const Q PalmFrame=FRotationMatrix::MakeFromYX(Palm*S,Across).ToQuat();
            Arm[Hand].Place(Wrist,P.Wrist[I],PalmFrame);
            for (int D=0;D<5;++D)
            {
                const double* K=Knuckles[D];
                V Start=Wrist+V(K[0],S*K[1],K[2]);
                Q Link=PalmFrame;
                for (int J=0;J<3;++J)
                {
                    const V A=FingersAt[D][J], B=J==2 ? P.Tip[I][D] : FingersAt[D][J+1];
                    Link=Swing(Link,Side,B-A);
                    Arm[Fingers+3*D+J].Place(Start,A,Link);
                    if (J<2) Start+=Side*Length[D][J];
                }
            }
        }

        const V Hip(.53,S*9.01,-1.45), Patella=Hip+Down*42.572, Ankle=Patella+Down*40.197;
        const Q Quad=Swing(P.Pelvis,Down,P.Knee[I]-P.Thigh[I]);
        const Q Shin=Swing(Quad,Down,P.Ankle[I]-P.Knee[I]);
        Arm[Socket].Place(Hip,P.Thigh[I],P.Pelvis);
        Arm[Fold].Place(Hip,P.Thigh[I],Q::Slerp(P.Pelvis,Quad,.5));
        Arm[Thigh].Place(Hip,P.Thigh[I],Quad);
        Arm[Knee].Place(Patella,P.Knee[I],Q::Slerp(Quad,Shin,.5));
        Arm[Calf].Place(Patella,P.Knee[I],Shin);
        Arm[Shoe].Place(Ankle,P.Ankle[I],P.Foot[I]);
        if (P.Recorded)
        {
            Arm[Toe]=Arm[Shoe];
            continue;
        }
        const V Pivot(16,0,-13.4657);
        const V Sole=P.Foot[I].GetAxisX();
        const Q Flat=FRotationMatrix::MakeFromZX(V::UpVector,Sole).ToQuat();
        const double Roll=FMath::SmoothStep(0.,.32,-Sole.Z);
        Arm[Toe].Place(Ankle+Pivot,P.Ankle[I]+P.Foot[I].RotateVector(Pivot),Q::Slerp(P.Foot[I],Flat,Roll));
    }
}
}

namespace
{
PlayerSkin::Asset Model;
}

bool LoadSkin() { return Model.Load(); }

void HoldRecordedRacket(HumanPose& Body,Pose& Racket)
{
    using namespace PlayerSkin;
    Racket.Hands[1]=Body.Wrist[1]+Body.HandDirection[1]*8.5;
    Racket.Racket=Racket.Hands[1]+Racket.Axis*Racquet::PalmToCenter;
    Body.ArticulatedHands=true;
    const V Axis=Racket.Axis;
    for (int I=0;I<2;++I)
    {
        const double Side=I ? 1. : -1.;
        const V Palm=Body.Wrist[I]+Body.HandDirection[I]*8.5;
        const V Handle=Racket.Hands[1]+Axis*(I ? 0. : 9.5);
        const double Grip=I ? 1. : FMath::Max(Racket.SupportGrip,1.-FMath::SmoothStep(16.,32.,V::Dist(Palm,Handle)));
        // The forearm can line up with the shaft at contact and flip the palm over.
        const V Guide=Body.Wrist[I]-Body.Shoulder[I]-V::UpVector*26.975;
        const V Reach=V::VectorPlaneProject(Guide,Axis).GetSafeNormal(UE_SMALL_NUMBER,Racket.Face);
        const V Fingers=Axis*.5+Reach*.8660254;
        const Q Closed=FRotationMatrix::MakeFromYX(Fingers*Side,Axis).ToQuat();
        const Q Free=FRotationMatrix::MakeFromYZ(Body.HandDirection[I]*Side,Body.Torso.GetAxisZ()).ToQuat();
        const Q Hand=Q::Slerp(Free,Closed,Grip);
        const V Ahead=Hand.GetAxisY()*Side;
        const V Held=Handle-Closed.GetAxisY()*(Side*10.35)+Closed.GetAxisZ()*2.8+Axis*.65;
        const V Wrist=FMath::Lerp(Body.Wrist[I],Held,Grip);
        if (Grip>0)
        {
            const V Extension=Wrist-Body.Shoulder[I];
            Body.Shoulder[I]+=Extension.GetSafeNormal()*FMath::Max(0.,Extension.Size()-57.3);
            Body.Elbow[I]=BendPoint(Body.Shoulder[I],Wrist,Body.Elbow[I],30.34,26.975).Key;
            Body.Wrist[I]=Wrist;
        }
        for (int D=0;D<5;++D)
        {
            const auto& K=Knuckles[D];
            auto& Joint=Body.Knuckle[I][D];
            Joint[0]=Wrist+Hand.RotateVector(V(K[0],Side*K[1],K[2]));
            Joint[1]=Joint[0]+Ahead*Length[D][0];
            Joint[2]=Joint[1]+Ahead*Length[D][1];
            Body.Tip[I][D]=Joint[2]+Ahead*(Length[D][1]*.82);
        }
        Grasp(Body.Knuckle[I],Body.Tip[I],Wrist,FMath::Lerp(Palm,Handle,Grip),Axis,Grip,I,Racket.Hands[1],Racket.Face);
    }
}

void DrawSkin(Surface& Target,const HumanPose& Pose,bool Far)
{
    using namespace PlayerSkin;

    Bone Bones[BoneCount];
    PoseBones(Pose,Bones);
    TArray<Bone,TInlineAllocator<256>> Groups;
    Groups.SetNumUninitialized(Model.Groups.Num());
    for (int32 I=0;I<Groups.Num();++I)
    {
        const auto& W=Model.Groups[I];
        auto& Frame=Groups[I];
        Frame.Mix(Bones[W.A],Bones[W.B],W.Blend/65535.);
        if (Target.Record) Target.Bases.Append({FVector3f(Frame.Origin),FVector3f(Frame.X),
            FVector3f(Frame.Y),FVector3f(Frame.Z)});
    }
    if (Target.BuildTopology)
    {
        Target.Indices.Append(Model.Indices);
        Target.Colors.Append(Model.Kit[int(Far)]);
        if (Target.Record) Target.Coordinates.Append(Model.Bind);
    }
    Target.Vertices.Reserve(Model.Bind.Num());
    for (const FVector4f& Point : Model.Bind)
    {
        const auto& B=Groups[int32(Point.W)];
        Target.Vertices.Add(B.Origin+B.X*Point.X+B.Y*Point.Y+B.Z*Point.Z);
    }
    Target.Normals.AddZeroed(Target.Vertices.Num());
    for (int32 I=0;I<Model.Indices.Num();I+=3)
    {
        const int32 A=Model.Indices[I], B=Model.Indices[I+1], C=Model.Indices[I+2];
        const auto Normal=(Target.Vertices[C]-Target.Vertices[A])^(Target.Vertices[B]-Target.Vertices[A]);
        Target.Normals[A]+=Normal;
        Target.Normals[B]+=Normal;
        Target.Normals[C]+=Normal;
    }
    for (auto& Normal : Target.Normals) Normal.Normalize();
}
}
