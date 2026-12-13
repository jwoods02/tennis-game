#include "Athlete.h"
#include "ProceduralMeshComponent.h"

namespace Tennis
{
namespace
{
using V = FVector;
const V Up(0,0,1), Front(1,0,0), Right(0,1,0);
V Yaw(double Degrees) { return Front.RotateAngleAxis(Degrees,Up); }
double Ease(double A, double B, double T) { return FMath::SmoothStep(A,B,T); }

V Joint(V A, V B, V Pole, double Upper, double Lower)
{
    const V Axis = (B-A).GetSafeNormal();
    const double D = FMath::Clamp((B-A).Size(),5.,Upper+Lower-.1);
    const double Mid = .5*(D+(Upper*Upper-Lower*Lower)/D);
    return A+Axis*Mid+V::VectorPlaneProject(Pole,Axis).GetSafeNormal()*
        FMath::Sqrt(FMath::Max(0.,Upper*Upper-Mid*Mid));
}

struct Ring { double T, Depth, Width, Offset = 0; };
constexpr uint32 Skin=0xc18260, Shirt=0xf1f3f2, Seam=0xb1bfc5, Shorts=0x192c47,
    Hair=0x271b18, Sole=0x36404a, Sock=0xe9eaea, Accent=0x32aca9, Frame=0x162233;

struct Surface
{
    TArray<V> Vertices, Normals;
    TArray<int32> Indices;
    TArray<FColor> Colors;
    bool BuildTopology=true;

    void BeginFrame(bool FirstFrame)
    {
        Vertices.Reset();
        Normals.Reset();
        BuildTopology=FirstFrame;
        if (FirstFrame)
        {
            Colors.Reset();
            Indices.Reset();
        }
    }

    void Loft(V A,V B,V Facing,uint32 RGB,std::initializer_list<Ring> Profile,int N=16,double Wrinkle=0)
    {
        const V Axis = (B-A).GetSafeNormal();
        V Across = (Axis^Facing).GetSafeNormal();
        if (Across.IsNearlyZero()) Across = (Axis^Right).GetSafeNormal();
        const V Forward = Across^Axis;
        const FColor Swatch((RGB>>16)&255,(RGB>>8)&255,RGB&255,184);
        const FColor Color = FLinearColor::FromSRGBColor(Swatch).ToFColor(false);
        const Ring* First = Profile.begin();
        for (auto It=First; It!=Profile.end(); ++It)
        {
            const Ring& R = *It;
            const Ring& Prev = It==First ? R : *(It-1);
            const Ring& Next = It+1==Profile.end() ? R : *(It+1);
            const V Center = FMath::Lerp(A,B,R.T)+R.Offset*Forward;
            const int Base = Vertices.Num();
            for (int i=0;i<N;++i)
            {
                const double Angle = 2*PI*i/N, C = FMath::Cos(Angle), S = FMath::Sin(Angle);
                const double Ripple = Wrinkle ? Wrinkle*FMath::Sin(7*Angle+3*R.T)*FMath::Sin(13*R.T+S) : 0;
                const V Radial = Forward*(C*R.Depth)+Across*(S*R.Width);
                Vertices.Add(Center+Radial*(1+Ripple));
                const V Around = Across*(C*R.Width)-Forward*(S*R.Depth);
                const V Along = (B-A)*(Next.T-Prev.T)+Forward*((Next.Depth-Prev.Depth)*C+Next.Offset-Prev.Offset)
                    +Across*((Next.Width-Prev.Width)*S);
                Normals.Add((Around^Along).GetSafeNormal());
                if (!BuildTopology) continue;
                Colors.Add(Color);
                if (It==First) continue;
                const int I=Base+i, J=Base+(i+1)%N;
                Indices.Append({I-N,I,J-N,J-N,I,J});
            }
        }
    }

    void Tube(V A,V B,double R,uint32 Color,int N=8)
    {
        Loft(A,B,Up,Color,{{0,R,R},{1,R,R}},N);
    }

    void Oval(V Center,V Size,V Direction,uint32 Color)
    {
        const double X=Size.X,Y=Size.Y;
        Loft(Center-Up*Size.Z,Center+Up*Size.Z,Direction,Color,
            {{0,.03,.03},{.08,.54*X,.54*Y},{.26,.88*X,.88*Y},{.5,X,Y},
             {.74,.88*X,.88*Y},{.92,.54*X,.54*Y},{1,.03,.03}},12);
    }

    void Apply(UProceduralMeshComponent& Mesh)
    {
        if (!Mesh.GetNumSections())
            Mesh.CreateMeshSection(0,Vertices,Indices,Normals,{},Colors,{},false);
        else
            Mesh.UpdateMeshSection(0,Vertices,Normals,{},Colors,{});
    }
};
}

Pose::Pose(const Practice& G,double Ahead)
{
    const bool ReadyToHit = G.Swing>G.Duration+.64;
    const double T = ReadyToHit ? -G.Duration : G.Swing-G.Duration;
    const double Power = G.Charge;
    const double Finish = Ease(0,.29,T), Recover = Ease(.29,.64,T);
    const double Active = ReadyToHit ? 0. : 1-Recover;
    const double Wing=G.Side;
    const double Read=FMath::Max(0.,Wing*G.Anticipation);
    const double Takeback=G.Load+(1-G.Load)*Read*.68;
    const double Prep = Takeback*(1-Ease(-G.Duration,0,T));
    const double Low=FMath::Clamp((95-G.Contact.Z)/65,0.,1.)*FMath::Max(Prep,Active);
    const bool Slice=G.Return==Stroke::Slice;
    const double Drive = Ease(-G.Duration,.055,T)*(1-Finish);
    const double Running = G.Velocity.Size2D()/545;
    const double Flight = FMath::Min(G.Feet[0].At.Z,G.Feet[1].At.Z);
    const double MidStance = FMath::Max(G.Feet[0].At.Z,G.Feet[1].At.Z)-Flight;
    const V Thrust = G.Effort.GetClampedToMaxSize2D(2300.);
    const double Coil=FMath::Max(Ease(0,.68,G.Load),.62*Read);
    const double UnitTurn=FMath::Max3(Coil,Ease(0,.32,G.Load)*.64,.83*Read);
    const double Transfer=Ease(-G.Duration,.09,T);
    const double Support=(1-Recover)*(1-Ease(85.,470.,G.Velocity.Size2D()))*G.StepIn*G.Balance;
    const auto PlantOffset=[&](int Leg)
    {
        const auto& Foot=G.Feet[Leg];
        return FMath::Clamp(Foot.At.Y-G.Player.Y,-33.,33.)*(1-Ease(0.,5.,Foot.At.Z));
    };
    const int Outside=int(Wing>0);
    const double LoadSide=PlantOffset(Outside)*.33*Coil;
    const double StepAcross=PlantOffset(1-Outside)*(.16+.17*Power);
    const V Shift=V(-8*Coil*(1-Transfer)+11*Power*Transfer,
        FMath::Lerp(LoadSide,StepAcross,Ease(-G.Duration,.15,T)),0)*Support;
    const V Breath = Up*(.7*FMath::Sin(G.Time*3.7));
    const double RunTurn = G.Velocity.Y*.085*Ease(300,510,G.Velocity.Size2D())*(1-Coil);
    Hips = RunTurn+Wing*((Wing<0 ? 65 : 45)*Coil*(1-Ease(-G.Duration,.04,T))
        - Active*(10*Drive+41*Finish)*(.3+.7*Power));
    const double Unwind=Ease(-G.Duration*.82,Wing<0 ? .124 : .067,T);
    Turn = RunTurn*.52+Wing*((Wing<0 ? 112 : 96)*UnitTurn*(1-Unwind)
        - Active*72*Finish*(.25+.75*Power));
    Look = Wing*(10*Prep-Active*16*Finish);
    Hip = G.Player+G.Velocity*Ahead+Shift+V(2,0,
        90-Prep*13-MidStance*.24+Flight*.35-Running*7-12*Low-4*(1-G.Balance)-Thrust.Size2D()*.0016)+Breath;
    for (int i=0;i<2;++i)
    {
        FootYaw[i]=G.Feet[i].Yaw;
        Ankles[i] = G.Feet[i].At+Up*8;
        const V Socket = Hip+Yaw(Hips+90)*(i ? 10 : -10);
        const double Reach = FMath::Square(89.)-V::DistSquared2D(Socket,Ankles[i]);
        Hip.Z = FMath::Min(Hip.Z,Ankles[i].Z+FMath::Sqrt(FMath::Max(0.,Reach)));
    }
    const double Across=Wing<0 ? Drive : 0;
    const double ReachLean=Drive*FMath::Clamp((G.Contact.Y-G.Player.Y)*Wing-(Wing>0 ? 99 : 81),0.,20.);
    Chest = Hip + V(9+Running*4+Drive*3+Low*7,Wing*(4*Prep+10*Low+12*Across+ReachLean*.66),
        48+2*Drive-7*Low-2*Across-4*(1-G.Balance))+G.Velocity*.005+Thrust*.0038;
    Head = Chest + V(6,1,22)+Breath*.45;
    for (int i=0;i<2;++i)
    {
        const double S = i ? 1 : -1;
        const V Socket = Hip+Yaw(Hips+90)*S*10;
        Knees[i] = Joint(Socket,Ankles[i],Yaw(S*24+Hips*.75),46,45);
        Shoulders[i] = Chest+Yaw(Turn+90)*S*20;
    }
    const V Ready = Chest+V(36,7,-21);
    const double Slot=Read*(ReadyToHit ? 1-Ease(0,.32,G.ReleaseIn) : 1.);
    const double Drop = FMath::Max(.58*Slot,Ease(-G.Duration,-.02,T));
    const V Back = Chest+V((Wing>0 ? -61 : -46)+18*Slot,Wing*38,Slice ? 7 : -3-25*Drop);
    const double Full=Ease(.08,.62,Power)*Ease(.2,.78,G.ImpactBalance);
    const V FinishHand=Slice ? V(38,-28*Wing,-17) : V(9,-24*Wing,21);
    const V End = Chest+FMath::Lerp(V(49,17*Wing,-12),FinishHand,Full);
    const V ReadyAxis = V(.56,.33,.74).GetSafeNormal();
    const V BackAxis = V(-.75,.53*Wing,Slice ? .85 : .98-1.45*Drop).GetSafeNormal();
    const V HitAxis = V(.22,Wing,FMath::Clamp((G.Contact.Z-90)/90,-.7,.57)).GetSafeNormal();
    const V FinishAxis=Slice ? V(.26,-.86*Wing,.33) : V(-.89,-.42*Wing,-.18);
    const V EndAxis = FMath::Lerp(V(.45,.66*Wing,.6),FinishAxis,Full).GetSafeNormal();
    const V Impact = G.Contact-HitAxis*Racquet::PalmToCenter-Front*BallRadius;
    const double Phase=FMath::Clamp(1+T/G.Duration,0.,1.);
    const double Through = Phase*Phase*(1.65-.65*Phase);
    // Sweep around the torso rather than cutting through it on the way back.
    const double Arc=4*Takeback*(1-Takeback);
    V Hand = FMath::Lerp(Ready,Back,Takeback)+V(17,19*Wing,6)*Arc;
    V Direction = FMath::Lerp(ReadyAxis,BackAxis,Takeback)+V(0,.28*Wing,.36)*Arc;
    if (!ReadyToHit)
    {
        Hand = FMath::Lerp(FMath::Lerp(Hand,Impact,Through),End,Finish);
        Hand.X += (8+28*Power)*FMath::Sin(PI*FMath::Clamp(T/.29,0.,1.));
        Hand.Z -= (Slice ? -9 : 4+9*Power)*FMath::Sin(PI*Through);
        Direction = FMath::Lerp(FMath::Lerp(Direction,HitAxis,Through),EndAxis,Finish);
        Direction += V(1.16,0,Slice ? .22 : 1.35)*Power*FMath::Sin(PI*FMath::Clamp(T/.29,0.,1.));
        Hand = FMath::Lerp(Hand,Ready,Recover);
        Direction = FMath::Lerp(Direction,ReadyAxis,Recover);
    }
    const bool TwoHands=Wing<0 && !Slice;
    const double Lag=FMath::Sin(PI*Through)*(1-Recover);
    Direction+=V(-.35,0,-.46)*Lag;
    // Carry the racket through impact on one tangent. Keep the earlier lag and later wrap.
    Brace=Ease(.26,.77,Phase)*(1-Ease(.035,.135,T));
    if (Brace>0)
    {
        const V Sweep=V::VectorPlaneProject(V(5.2,0,Slice ? -2. : 5.6),HitAxis);
        const V Firm=(HitAxis+Sweep*T).GetSafeNormal();
        Direction=FMath::Lerp(Direction.GetSafeNormal(),Firm,Brace);
    }
    Axis = Direction.GetSafeNormal();
    const V UpperGrip=Axis*8;
    SupportGrip=TwoHands ? FMath::Max(Ease(.03,.46,Takeback),Ease(0,.55,Phase))*(1-Ease(.21,.49,T)) : 0.;
    for (int i=0;i<3;++i)
    {
        Hand=Shoulders[1]+(Hand-Shoulders[1]).GetClampedToMaxSize(69.9);
        if (SupportGrip<=0) break;
        const V Limit=Shoulders[0]-UpperGrip;
        Hand=FMath::Lerp(Hand,Limit+(Hand-Limit).GetClampedToMaxSize(69.9),SupportGrip);
    }
    Hands[1]=Hand;
    const V NormalHint = FMath::Lerp(Front,V(.94,-.35,0),1-Active)+Up*(Slice ? .64*Prep : 0.);
    Face = V::VectorPlaneProject(NormalHint,Axis).GetSafeNormal();
    if (!Slice && T<0)
    {
        // Lowering the head and closing the string bed are independent rotations.
        const V Level=(Axis^Up).GetSafeNormal()*Wing;
        const V Down=V::VectorPlaneProject(-Up,Axis).GetSafeNormal();
        const double Angle=FMath::DegreesToRadians(Wing>0 ? 42. : 28.);
        const V Closed=Level*FMath::Cos(Angle)+Down*FMath::Sin(Angle);
        const double Set=Ease(.08,.56,Takeback)*Ease(.08,.38,Wing*Axis.Y);
        const double Square=Ease(.18,.96,Through);
        Face=FMath::Lerp(Face,Closed,Set*(1-Square)).GetSafeNormal();
    }
    if (Brace>0)
    {
        const V Square=V::VectorPlaneProject(Front,Axis).GetSafeNormal();
        Face=FMath::Lerp(Face,Square,Brace*.85).GetSafeNormal();
    }
    Racket = Hands[1]+Axis*Racquet::PalmToCenter;
    Hands[0] = FMath::Lerp(Chest+V(24,-24,-32),Chest+V(48,31*Wing,-7),Prep);
    Hands[0] = FMath::Lerp(Hands[0],Chest+V(22,-37,-26),Active*(Finish+Drive));
    Hands[0]=FMath::Lerp(Hands[0],Hand+UpperGrip,SupportGrip);
    for (int i=0;i<2;++i)
        Elbows[i] = Joint(Shoulders[i],Hands[i],V(-.8,i?.6:-.6,-1),32,38);
}

void Pose::TransferWeight(const Practice& G)
{
    const double Since=G.Swing-G.Duration;
    const bool Swinging=Since<=.64;
    const double Plant=FMath::Clamp(G.Balance,0.,1.)*(1-Ease(120.,520.,G.Velocity.Size2D()));
    const double Load=Ease(0.,.52,G.Load);
    const double Push=Swinging ? Ease(-G.Duration,.12,Since) : 0.;
    const double Through=Push*(1-Ease(.18,.52,Since))*(.4+.6*G.Charge);
    const double Outside=Load*(1-Push);
    // The shoulders follow the hips through the shot without moving the contact target.
    const V Travel=V(5*Through,G.Side*(3*Outside-4*Through),-3*Outside)*Plant;
    Chest+=Travel;
    Head+=Travel;
    for (int i=0;i<2;++i)
    {
        const V Tilt=Up*((i ? 1. : -1.)*G.Side*(3*Through-2*Outside)*Plant);
        Shoulders[i]+=Travel+Tilt;
        Elbows[i]+=(Travel+Tilt)*.5;
    }
}

void DrawPlayer(UProceduralMeshComponent& Mesh,const Practice& G,const Pose& P,bool RacketOnly)
{
    // Only the pose changes. The vertex order, colours and triangle indices are fixed.
    static thread_local Surface M;
    M.BeginFrame(!Mesh.GetNumSections());
    auto Body=[&]()
    {
    const V Forward = Yaw(P.Turn), Face = Yaw(P.Look), Side = Yaw(P.Look+90);
    const V H = P.Hip, C = P.Chest, Head = P.Head;
    M.Loft(H-Up*10,H+Up*11,Yaw(P.Hips),Shorts,
        {{0,6,10},{.24,13,18},{.51,15,19},{1,12,16}},24,.026);
    M.Loft(H+Up*3,C+Up*8,Forward,Shirt,
        {{0,12,16},{.025,14,18},{.09,15,18.6},{.13,13.7,17},{.19,14.4,18},
         {.32,13,17.3},{.51,13,18.3},{.72,15,21,1},{.82,14,23,1},
         {.88,12,24},{.94,10,20},{1,7,7}},32,.035);
    M.Loft(C,Head,Face,Skin,{{0,9,9},{.48,7,6.5},{.8,7,6.5}},16);
    M.Loft(C+Up*5,C+Up*8,Forward,Seam,{{0,10,12},{1,8,9}},20);
    M.Loft(Head-Up*11,Head+Up*11,Face,Skin,
        {{0,4,4,5},{.13,7,6,3},{.36,9.5,7.7,1},{.63,10,8},{.87,8,7},{1,.1,.1}},24);
    M.Loft(Head-Up*6,Head+Up*12,Face,Hair,
        {{0,3.8,6,-5},{.13,6.2,7.7,-4},{.45,10,8.65,-1},{.69,10.9,9},
         {.85,9.7,8.3,1},{.97,6,5,2},{1,.5,.5}},28,.038);
    M.Oval(Head+Face*10-Up*2,{2,1.65,2.6},Face,Skin);
    for (int i=0;i<2;++i)
    {
        const double S = i ? 1 : -1;
        M.Oval(Head+Side*S*7.9-Up*2,{1.7,1.4,3.1},Face,Skin);
        M.Oval(Head+Face*9.6+Side*S*3.5,{.65,1.5,.55},Face,Hair);
        const V Socket = H+Yaw(P.Hips+90)*S*10, K=P.Knees[i], A=P.Ankles[i];
        const V Toe = Yaw(G.Feet[i].Yaw);
        M.Loft(Socket,K,Toe,Skin,{{.32,10,8.6},{.65,9.1,7.8},{.87,7,5.9},{1,6,5.6}});
        M.Loft(Socket+Up*4,K,Toe,Shorts,{{0,12,10},{.22,14,11.5},{.55,12,10.6},
            {.68,12.4,10.7},{.7,10,9}},20,.038);
        M.Oval(K,{6.6,5.7,6.3},Toe,Skin);
        M.Loft(K,A,Toe,Skin,{{0,5.9,5.4},{.19,6.7,5.8,-1},{.37,7.4,6,-1.6},
            {.56,5.8,4.7,-1},{.85,3.9,3.6},{1,3.5,3.6}});
        M.Loft(K,A,Toe,Sock,{{.54,6.5,5.4,-1},{.57,6.7,5.5,-1},{.63,5.8,5,-1},
            {.83,4.5,4.1},{1,4.2,4.1}});
        M.Loft(K,A,Toe,Shorts,{{.59,6.6,5.6,-1},{.615,6.4,5.5,-1}});
        const V Heel = A-Up*7.9;
        M.Loft(Heel,Heel+Up*12,Toe,Shirt,{{0,13.4,5,6.8},{.08,14.5,5.9,7},
            {.24,14.5,6,7},{.36,13.6,5.65,7},{.5,11.7,5.4,5.8},
            {.72,8.3,5,2.4},{1,5.6,4.7,0}},20);
        M.Loft(Heel,Heel+Up*3,Toe,Sole,{{0,13.8,5.6,6.8},{.42,14.6,6,7}});
        M.Tube(Heel+Up*4-Toe*6,Heel+Up*8-Toe*6,2,Accent);
        const V Shoulder=P.Shoulders[i], E=P.Elbows[i], Palm=P.Hands[i];
        M.Loft(Shoulder,E,Forward,Skin,{{.18,6,6},{.53,6.5,6.1},{.86,5.3,4.6},{1,4.4,4.3}});
        M.Loft(Shoulder,E,Forward,Shirt,{{-.19,3.5,4},{-.07,7,7.7},{.12,9.6,9.1},
            {.42,8.4,8.1},{.5,8.7,8.2},{.53,6.8,6.8}},18,.025);
        M.Oval(E,{4.6,4.6,4.8},Forward,Skin);
        M.Loft(E,Palm,Up,Skin,{{0,4.2,4.2},{.21,5.2,5.1},{.46,4.4,4.3},
            {.77,3,3.1},{1,2.9,3.1}});
        M.Loft(E,Palm,Up,i?Shirt:Shorts,{{.59,4.4,4.4},{.77,3.9,3.9}});
        const double GripAmount=i ? 1. : FMath::Clamp(1.-V::Dist(Palm,P.Hands[1]+P.Axis*8)/10,0.,1.);
        const V Across=(P.Face^P.Axis).GetSafeNormal();
        const V Knuckles=Palm+Across*(i ? 1. : -1.)*GripAmount;
        M.Oval(Knuckles,{4.4,3.6,4.2},P.Face,Skin);
        for (int Finger=0;Finger<4;++Finger)
        {
            const V Wrap=Knuckles+P.Axis*((Finger-1.5)*1.55);
            M.Tube(Wrap+P.Face*2.6,Wrap+P.Face*2.6+Across*(i ? -3. : 3.),.94,Skin,6);
        }
    }
    };
    if (!RacketOnly) Body();
    const V Grip=P.Hands[1], D=P.Axis, R=P.Racket, W=(P.Face^D).GetSafeNormal();
    using namespace Racquet;
    M.Tube(Grip-D*ButtToPalm,Grip+D*14,1.76,Sock,12);
    M.Tube(Grip+D*14,Grip+D*17,1.36,Frame);
    for (double S : {-1.,1.})
        M.Tube(Grip+D*17,R-D*14.5+W*S*7,BeamRadius,Frame);
    auto Rim = [&](double A){ return R+D*((InnerLong+BeamRadius)*FMath::Cos(A))+W*((InnerShort+BeamRadius)*FMath::Sin(A)); };
    for (int i=0;i<40;++i)
        M.Tube(Rim(PI*i/20),Rim(PI*(i+1)/20),BeamRadius,i%20<4 ? Accent : Frame);
    for (int i=-9;i<=9;++i)
    {
        const double Offset=i*.1, Span=FMath::Sqrt(1-Offset*Offset);
        const V Center=R+D*InnerLong*Offset;
        M.Tube(Center-W*InnerShort*Span,Center+W*InnerShort*Span,.065,Seam,4);
    }
    for (int i=0;i<16;++i)
    {
        const double Offset=(i-7.5)/8.5, Span=FMath::Sqrt(1-Offset*Offset);
        const V Center=R+W*InnerShort*Offset;
        M.Tube(Center-D*InnerLong*Span,Center+D*InnerLong*Span,.065,Seam,4);
    }
    M.Apply(Mesh);
}

}
