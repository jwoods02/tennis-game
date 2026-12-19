#include "Skin.h"
#include "PlayerSkin.h"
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
bool Asset::Load()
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

        if (!P.ArticulatedHands)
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
        Arm[Toe]=Arm[Shoe];
    }
}
}

namespace
{
PlayerSkin::Asset Model;
}

bool LoadSkin() { return Model.Load(); }

GrippingHand::GrippingHand(FVector Shoulder,FVector WristGuide,FVector Handle,FVector Axis,FVector Face,int Index)
{
    const double Side=Index ? 1. : -1.;
    // The forearm can line up with the shaft at contact and flip the palm over.
    const FVector Guide=WristGuide-Shoulder-FVector::UpVector*26.975;
    const FVector Reach=FVector::VectorPlaneProject(Guide,Axis).GetSafeNormal(UE_SMALL_NUMBER,Face);
    const FVector Fingers=Axis*.5+Reach*.8660254;
    Rotation=FRotationMatrix::MakeFromYX(Fingers*Side,Axis).ToQuat();
    Wrist=Handle-Rotation.GetAxisY()*(Side*10.35)+Rotation.GetAxisZ()*2.8+Axis*.65;
}

namespace
{
struct StrokeGrip
{
    FVector Offset[2], Handle;
    FQuat Swing[2]{FQuat::Identity,FQuat::Identity};

    StrokeGrip(const HumanPose& Body,FVector Axis,double Support)
    {
        for (int I : {0,1})
        {
            const GrippingHand Grip(Body.Shoulder[I],Body.Wrist[I],FVector::ZeroVector,Axis,Body.Torso.GetAxisX(),I);
            Offset[I]=-Grip.Wrist-Axis*(I ? 0. : 9.5);
        }
        Handle=Body.Wrist[1]+Offset[1];
        if (Support<=0.) return;

        // With each elbow's recorded bend fixed, the handle lies on the intersection of two spheres.
        const FVector A=Body.Shoulder[0]+Offset[0], B=Body.Shoulder[1]+Offset[1];
        const FVector Left=Body.Wrist[0]-Body.Shoulder[0], Right=Body.Wrist[1]-Body.Shoulder[1];
        const double Distance=FVector::Dist(A,B);
        if (Distance<UE_SMALL_NUMBER) return;
        const FVector Along=(B-A)/Distance;
        const double X=(Left.SizeSquared()-Right.SizeSquared()+Distance*Distance)/(2.*Distance);
        const double Radius=FMath::Sqrt(FMath::Max(0.,Left.SizeSquared()-X*X));
        const FVector Centre=A+Along*X;
        const auto Aim=FVector::VectorPlaneProject(Left+Right,Along).GetSafeNormal(UE_SMALL_NUMBER,Body.Torso.GetAxisX());
        const FVector Shared=Centre+Aim*Radius;
        for (int I : {0,1})
        {
            const FVector From=Body.Wrist[I]-Body.Shoulder[I];
            const FVector To=Shared-Offset[I]-Body.Shoulder[I];
            Swing[I]=FQuat::Slerp(FQuat::Identity,FQuat::FindBetweenVectors(From,To),Support);
        }
        Handle=B+Swing[1].RotateVector(Right);
    }
};
}

FVector RecordedHandle(const HumanPose& Body,FVector Axis,double Support)
{
    return StrokeGrip(Body,Axis,Support).Handle;
}

void HoldRecordedRacket(HumanPose& Body,Pose& Racket,bool FollowWrist)
{
    using namespace PlayerSkin;
    TOptional<StrokeGrip> StrokeHands;
    if (FollowWrist) StrokeHands.Emplace(Body,Racket.Axis,Racket.SupportGrip);
    Racket.Hand=StrokeHands ? StrokeHands->Handle : Body.Wrist[1]+Body.HandDirection[1]*8.5;
    Racket.Racket=Racket.Hand+Racket.Axis*Racquet::PalmToCenter;
    Body.ArticulatedHands=true;
    const V Axis=Racket.Axis;
    for (int I=0;I<2;++I)
    {
        const double Side=I ? 1. : -1.;
        const V Palm=Body.Wrist[I]+Body.HandDirection[I]*8.5;
        const V Handle=Racket.Hand+Axis*(I ? 0. : 9.5);
        const double Grip=I ? 1. : FollowWrist ? Racket.SupportGrip :
            FMath::Max(Racket.SupportGrip,1.-FMath::SmoothStep(16.,32.,V::Dist(Palm,Handle)));
        const GrippingHand Closed(Body.Shoulder[I],Body.Wrist[I],Handle,Axis,FollowWrist ? Body.Torso.GetAxisX() : Racket.Face,I);
        const Q Free=FRotationMatrix::MakeFromYZ(Body.HandDirection[I]*Side,Body.Torso.GetAxisZ()).ToQuat();
        const Q Hand=Q::Slerp(Free,Closed.Rotation,Grip);
        const V Ahead=Hand.GetAxisY()*Side;
        V Wrist=FMath::Lerp(Body.Wrist[I],Closed.Wrist,Grip);
        if (StrokeHands)
        {
            const auto& Turn=StrokeHands->Swing[I];
            const V Shoulder=Body.Shoulder[I];
            Body.Elbow[I]=Shoulder+Turn.RotateVector(Body.Elbow[I]-Shoulder);
            Wrist=Shoulder+Turn.RotateVector(Body.Wrist[I]-Shoulder);
            Body.Wrist[I]=Wrist;
        }
        else if (Grip>0)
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
        Grasp(Body.Knuckle[I],Body.Tip[I],Wrist,FMath::Lerp(Palm,Handle,Grip),Axis,Grip,I,Racket.Hand,Racket.Face);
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
    }
    if (Target.BuildTopology)
    {
        Target.Indices.Append(Model.Indices);
        Target.Colors.Append(Model.Kit[int(Far)]);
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
