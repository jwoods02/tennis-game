#include "Human.h"
#include "AthleteSurface.h"

namespace Tennis
{
namespace Kit
{
using V = FVector;
constexpr uint32 White=0xfaf9f2, Ink=0x162036, Rubber=0x354051, Mesh=0xcad2d8;

struct Palette
{
    uint32 Skin, Shadow, Lip, Hair, Light, Shirt, Panel, Shorts, Trim;
};
constexpr Palette Home{0xd99466,0xa65a3c,0x73352c,0x321f1c,0x583427,0x1677ec,0x153ca4,0x142448,0xd6fa52};
constexpr Palette Away{0x965739,0x6f3929,0x472223,0x1a1418,0x302324,0xfa5038,0xb12536,0xf3f2e9,0xffc065};

struct Frame
{
    V Center, X, Y, Z;
    Frame(V Origin,FQuat Rotation)
        : Center(Origin), X(Rotation.GetAxisX()), Y(Rotation.GetAxisY()), Z(Rotation.GetAxisZ()) {}
    V operator()(double A,double B,double C) const { return Center+X*A+Y*B+Z*C; }
};

void Round(Surface& M,V Center,V Axis,V Face,double X,double Y,double Z,uint32 Color,int Sides=10)
{
    M.Loft(Center-Axis*Z,Center+Axis*Z,Face,Color,
        {{0,.02,.02},{.13,.68*X,.68*Y},{.5,X,Y},{.87,.68*X,.68*Y},{1,.02,.02}},Sides);
}

void Head(Surface& M,const HumanPose& P,const Palette& C,bool Far)
{
    const Frame H(P.Head,P.Look);
    const V Base=H(0,0,-11), Top=H(0,0,11);
    M.Loft(Base,Top,H.X,C.Skin,
        {{0,.1,.1,6.1},{.025,3.6,3.5,5.6},{.11,6.8,5.8,2.6},{.24,8.65,6.9,1},
         {.39,9.75,7.7,.25},{.51,9.65,7.8,.05},{.59,10.15,7.9},{.75,9.8,7.8},
         {.9,7.65,6.6},{1,.1,.1}},32);
    for (double S : {-1.,1.})
    {
        Round(M,H(-.4,S*7.65,-1.5),H.Z,H.X,1.45,1.1,2.95,C.Skin);
        Round(M,H(.1,S*8.47,-1.5),H.Z,H.X,.9,.34,1.75,C.Shadow);
        const V Eye=H(8.78,S*3.03,.04), Normal=(H.X+H.Y*(S*.49)).GetSafeNormal();
        Round(M,Eye,H.Z,Normal,.61,1.55,.66,White);
        Round(M,Eye+Normal*.48-H.Y*(S*.18),H.Z,Normal,.25,.62,.65,C.Hair);
        Round(M,Eye+Normal*.69+H.Z*.21,H.Z,Normal,.09,.13,.13,White,6);
        M.Tube(H(9.75,S*1.7,.41),H(8.25,S*4.55,.67),.18,C.Hair);
        M.Tube(H(10,S*1.44,1.36),H(9,S*3.93,2.04),.42,C.Hair);
        M.Tube(H(9,S*3.93,2.04),H(7.37,S*5.49,1.74),.3,C.Hair);
        Round(M,H(10.12,S*.91,-3.34),H.Z,H.X,.88,.7,.58,C.Skin);
        M.Tube(H(9.8,0,-5.63),H(9.19,S*2.11,-5.78),.19,C.Lip);
    }
    M.Loft(H(9.5,0,-3.93),H(9.5,0,1.58),H.X,C.Skin,
        {{0,.4,.74},{.12,1.38,1.29,1},{.25,1.4,1.14,1},{.78,.97,.78,.11},{1,.55,.86}},12);
    Round(M,H(9.47,0,-6.11),H.Z,H.X,.41,1.53,.31,C.Shadow);
    M.Loft(H(0,0,-6),H(0,0,12.5),H.X,C.Hair,
        {{0,2.9,4.4,-5.7},{.1,4.48,6.42,-5.35},{.38,6.6,8.6,-4.16},{.52,9.61,8.51,-1.46},
         {.65,10.82,8.8,-.24},{.8,10.12,8.47,-.48},{.95,7.3,6.5,-.7},{1,.1,.1}},24,.035);
    if (Far)
    {
        for (int J=0;J<14;++J)
        {
            const double A=2*PI*J/14;
            Round(M,H(7*FMath::Cos(A),5.68*FMath::Sin(A),9+.46*(J%3)),H.Z,H.X,
                2.96,2.74,3.09,J%3 ? C.Hair : C.Light);
        }
    }
    else
    {
        for (int J=-3;J<=3;++J)
        {
            const double Lift=2.1-.19*J*J;
            M.Loft(H(-7.8,J*1.6,8.6),H(10.4,J*1.91+1,8.5+Lift),H.Z,J%3 ? C.Hair : C.Light,
                {{0,.4,.3},{.4,2.03,2.11,1.3},{.76,2.76,2.29,1.5},{.95,1.96,1.62,.6},{1,.1,.1}},10);
        }
    }
    M.Loft(H(0,0,3.25),H(0,0,6.98),H.X,Far ? Ink : White,
        {{0,10.6,8.9,-.34},{.1,11,9.1,-.34},{.88,11.13,9.16,-.24},{1,10.7,8.9,-.24}},28);
    M.Loft(H(0,0,4.02),H(0,0,4.57),H.X,Far ? C.Trim : C.Shirt,{{0,11.13,9.23,-.34},{1,11.16,9.24,-.34}},28);
}

void Shoe(Surface& M,const HumanPose& P,const Palette& C,int I)
{
    const FQuat Q=P.Foot[I];
    const Frame F(P.Ankle[I]-Q.GetAxisZ()*13.4657,Q);
    const V Bottom=F.Center, Top=F(0,0,14);
    M.Loft(Bottom,Top,F.X,Rubber,{{0,.1,.1,6},{0,11.65,5.45,4.35},{.046,12.83,5.95,5.07},
        {.088,13.5,6,5.66}},24);
    M.Loft(Bottom,Top,F.X,White,{{.07,13.24,5.93,5.54},{.12,13.94,6.2,6.04},{.23,14.2,6.24,6.49},
        {.28,13.89,6.16,6.54}},24);
    M.Loft(Bottom,Top,F.X,Mesh,{{.26,13.95,6.14,6.54},{.38,13.52,6.06,6.28},
        {.48,12.4,5.84,5.34},{.58,9.59,5.52,2.94},{.8,7.14,5.22,.9},{.96,5.89,4.82,.44},{1,.1,.1}},24);
    M.Loft(Bottom,Top,F.X,C.Panel,{{.25,7.2,5.31,-.54},{.48,7,5.64,-.22},{.72,6.34,5.46,-.2},
        {.93,6.22,5.01,.22},{.96,5.93,4.9,.3}},20);
    M.Loft(Bottom,Top,F.X,White,{{.89,6.33,5.22,.16},{.98,6.26,5.24,.19},{1.04,5.67,4.79,.26},{1.04,3.27,3.5}},20);
    M.Tube(F(-7.46,0,4),F(-5.89,0,12.72),1,C.Trim);
    for (double S : {-1.,1.})
    {
        M.Tube(F(1,S*5.31,5),F(6.4,S*4.1,10),.83,C.Trim);
        M.Tube(F(4.1,S*5.92,5),F(8.57,S*4.37,8.55),.69,C.Shirt);
    }
    for (int J=0;J<4;++J)
    {
        const double X=6.04+1.74*J, Z=12.54-1.61*J;
        M.Tube(F(X,-2.67,Z-.57),F(X,0,Z+.19),.38,White);
        M.Tube(F(X,0,Z+.19),F(X,2.67,Z-.57),.38,White);
    }
}

void Leg(Surface& M,const HumanPose& P,const Palette& C,int I)
{
    const V H=P.Thigh[I], K=P.Knee[I], A=P.Ankle[I], F=P.Foot[I].GetAxisX();
    M.Loft(H,K,F,C.Skin,{{.35,10,9},{.56,9.65,8.2,.48},{.74,8.07,7.15,.74},
        {.9,6.39,6.05,.16},{1,5.89,5.73}});
    M.Loft(H,K,F,C.Shorts,{{-.23,1,1},{-.1,11,9},{.09,13.77,11.1},{.3,13.12,10.45},
        {.52,11.84,10.02,1},{.58,12.06,10.19,.93},{.59,8.35,7.12,.76}},20,.03);
    M.Loft(H,K,F,C.Panel,{{.51,12.36,10.47,1},{.576,12.44,10.58,.93}},20,.017);
    M.Loft(H,K,F,C.Trim,{{.512,12.55,10.7,1},{.531,12.56,10.72,1}},20,.017);
    Round(M,K,(K-H).GetSafeNormal(),F,6.45,5.86,6.26,C.Skin,16);
    M.Loft(K,A,F,C.Skin,{{0,5.92,5.59},{.14,5.98,5.24,-.72},{.28,7.1,6.37,-1.42},
        {.39,7.42,6.09,-1.53},{.51,6.04,5.01,-1.22},{.69,4.44,3.94,-.74},{1,3.71,3.41}});
    M.Loft(K,A,F,White,{{.549,5.17,4.36,-1},{.56,6.23,5.28,-1},{.61,5.99,5.08,-.91},
        {.72,4.98,4.33,-.78},{.91,4.05,3.97},{1.16,4,3.98}});
    M.Loft(K,A,F,C.Panel,{{.58,6.32,5.45,-1},{.612,6.14,5.26,-.91}});
    M.Loft(K,A,F,C.Shirt,{{.63,5.98,5.12,-.91},{.652,5.79,4.99,-.86}});
    Shoe(M,P,C,I);
}

void Arm(Surface& M,const HumanPose& P,const Palette& C,int I)
{
    const V S=P.Shoulder[I], E=P.Elbow[I], W=P.Wrist[I], F=P.Torso.GetAxisX();
    M.Loft(S,E,F,C.Skin,{{.24,6.3,6.1},{.46,6.76,6.19},{.64,6.53,5.86},{.82,5.16,4.67},{1,4.21,4.13}});
    M.Loft(S,E,F,C.Shirt,{{-.23,.2,.2},{-.18,5.43,5.57},{-.06,8.2,8.34},{.15,9.07,8.56},
        {.35,8.25,7.76},{.45,8.47,7.91},{.46,5.24,5.41}},18,.026);
    M.Loft(S,E,F,C.Panel,{{.34,8.57,8.12},{.446,8.72,8.17}},18,.019);
    M.Loft(S,E,F,C.Trim,{{.401,8.81,8.28},{.426,8.86,8.32}},18,.019);
    Round(M,E,(W-E).GetSafeNormal(),F,4.41,4.46,4.82,C.Skin,14);
    M.Loft(E,W,F,C.Skin,{{0,4.27,4.13},{.19,5.27,4.99},{.32,5.28,4.87},{.54,4.25,3.97},
        {.8,3.1,3},{1,3,2.97}});
    M.Loft(E,W,F,I ? White : C.Panel,{{.64,3.84,3.63},{.65,4.42,4.35},{.91,4.09,4.05},{.93,3.14,3.15}});
    M.Loft(E,W,F,I ? C.Shirt : C.Trim,{{.72,4.44,4.38},{.77,4.37,4.34}});
    const auto& Hand=P.Knuckle[I];
    const V Knuckles=(Hand[1][0]+Hand[2][0])*.5;
    const V Across=(Hand[0][0]-Hand[3][0]).GetSafeNormal();
    M.Loft(W,Knuckles,Across,C.Skin,{{-.24,.42,.42},{-.11,2.79,2.38},{.3,3.94,2.47},
        {.72,4.49,2.21},{.96,4.03,1.89},{1.13,.6,.46}},14);
    for (int Digit=0;Digit<5;++Digit)
    {
        const double Radius=Digit==4 ? 1.27 : Digit==3 ? .89 : 1.02;
        for (int J=0;J<3;++J)
        {
            const V A=Hand[Digit][J], B=J==2 ? P.Tip[I][Digit] : Hand[Digit][J+1];
            const double R=Radius*(1-.09*J);
            M.Loft(A,B,Across,C.Skin,{{-.26,.15,.15},{-.06,R,R},{.77,R*.94,R*.94},
                {1.06,R*.77,R*.77},{1.2,.11,.11}},7);
        }
    }
}
}

void DrawHuman(Surface& M,const HumanPose& P,bool Far)
{
    using namespace Kit;
    const Palette& C=Far ? Away : Home;
    const Frame T(P.Chest,P.Torso);
    const V H=P.Hip, Base=H-T.Z*1.8, Top=T(0,0,8);
    M.Loft(H-V::UpVector*13,H+V::UpVector*10,P.Pelvis.GetAxisX(),C.Shorts,
        {{0,6,9},{.18,12,16,-1.23},{.43,14.8,19.24,-1.52},{.73,14,18.47,-.95},{1,12,16}},24,.019);
    M.Loft(Base,Top,T.X,C.Shirt,{{0,12,15},{.02,14.6,18.89},{.11,15,19},{.16,14.1,17.84},
        {.22,14.44,18.37},{.34,13.15,17.56},{.47,13.02,18.37},{.62,14.07,20.34},
        {.74,14.62,22.07,.85},{.84,13.35,23.31,.64},{.91,11.74,21.91},
        {.97,9.33,14.48},{1,7.53,7.82}},32,.022);
    M.Loft(Base,Top,T.X,C.Panel,{{.016,14.89,19.12},{.073,15.41,19.52}},32,.022);
    M.Loft(Base,Top,T.X,C.Trim,{{.07,15.52,19.67},{.084,15.55,19.69}},32,.022);
    M.Loft(P.Chest,P.Head,T.X,C.Skin,{{0,9,9},{.33,7.4,6.82},{.53,6.38,5.86},{.8,6.61,6.05}},20);
    M.Loft(T.Center,Top+T.Z,T.X,C.Panel,{{.48,11.53,12.28},{.87,9.41,10.45},{1,7.04,6.31}},24);
    M.Loft(T.Center,Top+T.Z,T.X,C.Trim,{{.83,9.97,10.96},{.92,8.93,9.51}},24);
    for (int J=0;J<2;++J)
        M.Tube(T(14.47-J*.66,-7.1-J*2.19,-9.6),T(14.43-J*.55,-6.07-J*2.19,-6.66),.63,White);
    Kit::Head(M,P,C,Far);
    for (int I=0;I<2;++I)
    {
        Kit::Arm(M,P,C,I);
        Kit::Leg(M,P,C,I);
    }
}
}
