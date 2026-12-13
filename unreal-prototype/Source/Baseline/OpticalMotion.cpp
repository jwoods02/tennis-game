#include "OpticalMotion.h"
#include "LeastSquares.h"
#include "SliceMotion.h"
#include "Athlete.h"

namespace Tennis
{
namespace Optics
{
using V=FVector;
using Q=FQuat;

double Ramp(double A,double B,double T)
{
    return FMath::SmoothStep(A,B,T);
}

double Zone(double Start,double In,double Out,double End,double T)
{
    return Ramp(Start,In,T)*(1-Ramp(Out,End,T));
}

V Arc(V A,V B,double T)
{
    const Q Rotation=Q::FindBetweenNormals(A.GetSafeNormal(),B.GetSafeNormal());
    return Q::Slerp(Q::Identity,Rotation,T).RotateVector(A);
}

double BlendYaw(double A,double B,double T)
{
    return A+T*FMath::FindDeltaAngleDegrees(A,B);
}

double Across(V Line)
{
    return FMath::RadiansToDegrees(FMath::Atan2(-Line.X,Line.Y));
}

V GripOffset(const StrokeCapture& C,int Hand)
{
    const double Tilt=FMath::DegreesToRadians(FMath::Abs(C.Diagonal[Hand])+12.71);
    const double Roll=FMath::DegreesToRadians(C.PalmRoll[Hand]);
    return Q(V::ForwardVector,Roll).RotateVector(V(10.48*FMath::Sin(Tilt)-.65,
        Hand ? 2.8 : -2.8,10.48*FMath::Cos(Tilt)));
}

struct UpperBody
{
    V Spine, Shoulders[2], Wrist[2], Pole[2], Palm;
    V Biceps[2];
    double Bend[2];
    double Yaw=0;

    UpperBody(const StrokeCapture& C,const OpticalFrame& F,Q R)
    {
        const V AcrossShoulders=(F[17]-F[9]).GetSafeNormal();
        Spine=(F[2]-F[0]).GetSafeNormal()*48;
        const Q Unlean=Q::FindBetweenNormals(Spine.GetSafeNormal(),V::UpVector);
        Yaw=Across(Unlean.RotateVector(AcrossShoulders));
        for (int i=0;i<2;++i)
        {
            const int Base=i ? 17 : 9;
            const V Upper=(F[Base+1]-F[Base]).GetSafeNormal();
            const V Lower=(F[Base+2]-F[Base+1]).GetSafeNormal();
            Biceps[i]=Upper;
            Bend[i]=FMath::Acos(FMath::Clamp(Upper|Lower,-1.,1.));
            Shoulders[i]=Spine+AcrossShoulders*(i ? 18.5 : -18.5);
            Wrist[i]=Shoulders[i]+Upper*30.34+Lower*26.99;
            const V Line=(Wrist[i]-Shoulders[i]).GetSafeNormal();
            Pole[i]=V::VectorPlaneProject(Upper,Line).GetSafeNormal();
        }
        Palm=Wrist[1]+R.RotateVector(GripOffset(C,1));
        if (C.Wing<0)
            Palm=FMath::Lerp(Palm,Wrist[0]+R.RotateVector(GripOffset(C,0)-V(9.5,0,0)),.5);
    }
};

struct ContactFit
{
    Q Torso=Q::Identity, Shaft=Q::Identity;
    V Arm[2]{};
    double Span[2]{};
    using Fit=LeastSquares<5,15>;
    using Variables=Fit::Variables;
    using Error=Fit::Residuals;

    void Solve(const StrokeCapture& C,const UpperBody& Base,V Goal,double Closure,double Azimuth)
    {
        const double Elevation=FMath::Asin(C.Impact.Racket(C.Wing).GetAxisX().Z);
        const int First=C.Wing>0 ? 1 : 0;
        auto Evaluate=[&](const Variables& A,Error& E)
        {
            for (int j=0;j<5;++j) E[j]=A[j];
            Torso=Q(V::RightVector,A[0]*.15)*Q(V::ForwardVector,-A[1]*.17)*Q(V::UpVector,A[2]*.22);
            const double Yaw=Azimuth+A[3]*.16;
            const double Up=Elevation+A[4]*.31;
            const V Axis(FMath::Sin(Yaw)*FMath::Cos(Up),C.Wing*FMath::Cos(Yaw)*FMath::Cos(Up),FMath::Sin(Up));
            Shaft=FRotationMatrix::MakeFromXZ(Axis,C.Wing*V(1,0,Closure)).ToQuat();
            for (int i=First;i<2;++i)
            {
                const V Socket=GripOffset(C,i)+V(Racquet::PalmToCenter-(i ? 0. : 9.5),0,0);
                Arm[i]=Goal-Shaft.RotateVector(Socket)-Torso.RotateVector(Base.Shoulders[i]);
                const V Reference=Base.Wrist[i]-Base.Shoulders[i];
                const V ErrorVec=(Arm[i]-Torso.RotateVector(Reference))/13;
                Span[i]=Arm[i].Size();
                const int J=5+i*5;
                E[J]=ErrorVec.X;
                E[J+1]=ErrorVec.Y;
                E[J+2]=ErrorVec.Z;
                E[J+3]=(Span[i]-Reference.Size())/2.15;
                E[J+4]=FMath::Max(0.,Span[i]-55.5)*1.8;
            }
        };
        auto Clamp=[](int j,double X)
        {
            const double Range=j==3 ? 1.8 : 2.15;
            return FMath::Clamp(X,-Range,Range);
        };
        Variables A{};
        Fit::Solve(A,Evaluate,Clamp,6,.65);
    }
};

void Warp(UpperBody& Body,Q& R,const StrokeCapture& C,V Goal,double Closure,double Azimuth,double Weight)
{
    if (Weight<=0) return;
    const Q Hit=C.Impact.Racket(C.Wing);
    const UpperBody Base(C,C.Impact,Hit);
    ContactFit Fit;
    Fit.Solve(C,Base,Goal,Closure,Azimuth);
    const Q Delta=Q::Slerp(Q::Identity,Fit.Torso,Weight);
    R=Q::Slerp(Q::Identity,Fit.Shaft*Hit.Inverse(),Weight)*R;
    Body.Spine=Delta.RotateVector(Body.Spine);
    for (int i=0;i<2;++i)
    {
        V Relative=Body.Wrist[i]-Body.Shoulders[i];
        Body.Shoulders[i]=Delta.RotateVector(Body.Shoulders[i]);
        if (i || C.Wing<0)
        {
            const V Ref=Base.Wrist[i]-Base.Shoulders[i];
            const Q Swing=Q::Slerp(Q::Identity,Q::FindBetweenNormals(Ref.GetSafeNormal(),Fit.Arm[i].GetSafeNormal()),Weight);
            const double Length=Relative.Size()+(Fit.Span[i]-Ref.Size())*Weight;
            Relative=Swing.RotateVector(Relative.GetSafeNormal())*Length;
            Body.Pole[i]=Swing.RotateVector(Body.Pole[i]);
            Body.Biceps[i]=Swing.RotateVector(Body.Biceps[i]);
        }
        else
        {
            Relative=Delta.RotateVector(Relative);
            Body.Pole[i]=Delta.RotateVector(Body.Pole[i]);
            Body.Biceps[i]=Delta.RotateVector(Body.Biceps[i]);
        }
        Body.Wrist[i]=Body.Shoulders[i]+Relative;
    }
    Body.Yaw=Across(Q::FindBetweenNormals(Body.Spine.GetSafeNormal(),V::UpVector).RotateVector(Body.Shoulders[1]-Body.Shoulders[0]));
    Body.Palm=Body.Wrist[1]+R.RotateVector(GripOffset(C,1));
    if (C.Wing<0)
        Body.Palm=FMath::Lerp(Body.Palm,Body.Wrist[0]+R.RotateVector(GripOffset(C,0)-V(9.5,0,0)),.5);
}

void OriginalLegs(Pose& P,const OpticalFrame& Frame,V Origin,double Weight)
{
    P.Hip=FMath::Lerp(P.Hip,Origin+Frame[0],Weight);
    P.Hips=BlendYaw(P.Hips,Across(Frame[12]-Frame[4]),Weight);
    for (int i=0;i<2;++i)
    {
        const int Base=i ? 12 : 4;
        const V Shoe=Frame[Base+4]-Frame[Base+3];
        const double Yaw=Shoe.Rotation().Yaw;
        const double Heel=FMath::Clamp(-Shoe.Rotation().Pitch-11.,0.,69.);
        const double Radians=FMath::DegreesToRadians(Heel);
        const double Sole=16*FMath::Sin(Radians)+13.4657*FMath::Cos(Radians);
        V Ankle=Origin+Frame[Base+2];
        Ankle.Z=FMath::Max(Sole,Ankle.Z+3.5)-5.4657;
        P.Ankles[i]=FMath::Lerp(P.Ankles[i],Ankle,Weight);
        P.FootYaw[i]=BlendYaw(P.FootYaw[i],Yaw,Weight);
        P.Heel[i]=FMath::Lerp(P.Heel[i],Heel,Weight);
        P.Knees[i]=FMath::Lerp(P.Knees[i],Origin+Frame[Base+1],Weight);
    }
}
}

void OpticalMotion::Prepare(const StrokeLibrary& Library,const DriveMotion& Drive,const Practice& G)
{
    Practice Prediction=G;
    const bool Preview=G.Assist && !G.Holding && !G.Committed;
    if (Preview) Prediction.Press();
    while (Prediction.Frame<Prediction.HitFrame)
    {
        Prediction.Move(FVector::ZeroVector);
        ++Prediction.Frame;
    }
    Landing=Prediction.Player;
    Run=Prediction.Velocity;
    Target=G.Contact-FVector(BallRadius,0,0);
    if (G.OutsideStrikeZone(G.Contact-Landing))
    {
        const FVector Rest(45,G.Side>0 ? 100 : -81,97);
        Target=Landing+Rest+(Target-Landing-Rest).GetClampedToMaxSize(26.);
    }
    Type=G.Return;
    Charge=FMath::Min(1.,Prediction.Charge+FMath::Max(G.ReleaseIn,0.)/.68);
    const bool Keep=Anticipating && Clip;
    Anticipating=Preview;
    if (!Keep) Clip=Library.Select(Drive,Target-Landing,Run,Type,Charge);
    Read=true;
    Released=false;
    if (Keep) return;
    Speed=Raw ? 1. : FMath::Lerp(.78,1.09,Charge);
    if (Clip && G.ModelStroke && !Raw)
    {
        const auto Plan=SwingIntent::Plan(Type,Charge,0.,Prediction.Balance,G.Contact-Landing,G.Side);
        Speed=FMath::Clamp(Plan.Forward/FMath::Max(900.,Clip->Velocity.X),.72,1.16);
    }
}

void OpticalMotion::Advance(const StrokeLibrary& Library,DriveMotion& Drive,const Practice& G,int Feed)
{
    SampleTime(Library,Drive,G,Feed);
    Pose& Body=Current.Emplace(G);
    Drive.Apply(G,Body);
    Apply(Drive,G,Body);
    if (!Raw) Path.Advance(Body,Drive);
}

void OpticalMotion::SampleTime(const StrokeLibrary& Library,DriveMotion& Drive,const Practice& G,int Feed)
{
    using namespace Optics;
    if (Point!=Feed)
    {
        const bool Original=Raw;
        *this=OpticalMotion{};
        Point=Feed;
        Raw=Original;
    }
    const double T=Drive.Frame;
    const bool Incoming=G.State==Phase::Incoming && G.HitFrame>0;
    if (T < -46 || T>=46 || (Clip && Clip->Wing!=Drive.Wing))
    {
        Clip=nullptr;
        PhaseWeight=Influence=0;
        Read=Anticipating=false;
    }
    const bool Aiming=G.Holding || G.Committed;
    const bool ReadAhead=G.Assist && T>=-24 && G.Frame<G.HitFrame && !G.Released;
    if (Incoming && Drive.Wing==G.Side && T>=-33 && T<0 && G.Return!=Stroke::Slice &&
        ((!Read && (Aiming || ReadAhead)) || (Anticipating && Aiming)))
        Prepare(Library,Drive,G);
    if (G.Committed && Clip && !Released)
    {
        Released=true;
        Charge=G.Charge;
    }
    Drive.Stance={};
    if (!Clip) return;
    PhaseWeight=FMath::Min(1.,PhaseWeight+Step*5.);
    if (!Raw && T<0)
    {
        double Rate=FMath::Lerp(.78,1.09,Charge);
        if (G.ModelStroke)
        {
            const auto Plan=SwingIntent::Plan(Type,Charge,Released ? G.Error : 0.,G.Balance,Target-Landing,Drive.Wing);
            Rate=FMath::Clamp(Plan.Forward/FMath::Max(900.,Clip->Velocity.X),.72,1.16);
        }
        Speed+=FMath::Clamp(Rate-Speed,-Step*1.8,Step*1.8);
    }
    const double Pre=Clip->Strike/Clip->Hz*60;
    const double Post=(Clip->Samples.Num()-1-Clip->Strike)/Clip->Hz*60;
    const double SourceTime=T*Speed;
    const double Enter=Ramp(-Pre-4,FMath::Min(-8.,-Pre+12),SourceTime);
    const double Exit=1-Ramp(FMath::Max(8.,Post-4.),Post+10,SourceTime);
    Influence=FMath::Min3(Enter,Exit,Ramp(0,1,PhaseWeight))*Zone(-36,-18,20,42,T);
    SourceFrame=FMath::Clamp(Clip->Strike+SourceTime*Clip->Hz/60,0.,double(Clip->Samples.Num()-1));
    if (Raw || !Drive.Athletic) return;
    auto& Guide=Drive.Stance;
    const auto Load=Clip->Sample(Clip->Strike-.12*Clip->Hz);
    Guide.Plant=Drive.Wing<0 ? .83 : .35;
    for (int i=0;i<2;++i)
    {
        const int Foot=i ? 14 : 6;
        const V Relative=Load[Foot]-Load[0];
        const double Heading=(Load[Foot+2]-Load[Foot+1]).Rotation().Yaw;
        const bool Rear=i==(Drive.Wing>0);
        const double Along=Rear ? FMath::Clamp(Relative.X-6.,-41.,-30.) : FMath::Clamp(Relative.X,23.,34.);
        const double Side=Rear ? FMath::Clamp(Relative.Y*Drive.Wing,-14.,8.) : -12.;
        Guide.Feet[i]=V(Along,Side*Drive.Wing,0);
        Guide.Yaw[i]=FMath::Clamp(Heading*Drive.Wing,23.,Rear ? 100. : 45.)*Drive.Wing;
    }
    if (Influence<=0) return;
    const auto Sample=Clip->Sample(SourceFrame);
    const double Running=Ramp(60,240,Run.Size2D());
    Guide.Turn=Across(Sample[12]-Sample[4]);
    Guide.Weight=Influence*(.88-.55*Running)*(1.-.72*Ramp(7,23,T));
    Guide.Height=Sample[0].Z;
    for (int i=0;i<2;++i)
    {
        const int Hip=i ? 12 : 4;
        Guide.Knee[i]=(Sample[Hip+1]-(Sample[Hip]+Sample[Hip+2])*.5).Rotation().Yaw;
    }
    const V Shift=Sample[0]-Clip->Impact[0];
    const V Toward=Target-Landing-Clip->Reach-V(-2,Drive.Wing*6.,0);
    V Offset=V(.21*Shift.X,.18*Shift.Y,.24*Shift.Z)*(1-.65*Running)
        +V(Toward.X*.25,Toward.Y*.5,(Clip->Impact[0].Z-82)*.4);
    Guide.Offset=Offset.GetClampedToMaxSize(10.)*Influence;
}

void OpticalMotion::Apply(const DriveMotion& D,const Practice& G,Pose& P) const
{
    using namespace Optics;
    P.Constrained=true;
    P.TopRoll=106.;
    P.TopDiagonal=9.;
    if (!Raw) ApplySlice(P,D,G);
    const double W=Influence;
    if (!Clip || W<=0) return;
    const int Side=Clip->Wing;
    const double T=D.Frame;
    const bool Back=Side<0;
    const bool Flat=Type==Stroke::Flat;
    const bool Loop=Type==Stroke::Loop;
    const double Race=Ramp(50,250,Run.Size2D());
    const OpticalFrame Sample=Clip->Sample(SourceFrame);
    const auto& Impact=Clip->Impact;
    const double Spring=Zone(-13,-3,2,12,T);
    const double After=Back ? Zone(0,5,7,15,T) : Zone(0,9,15,29,T);
    const double Before=Zone(-17,-6,-5,0,T);
    const double Shape=Raw ? 0 : Flat ? -1. : Loop ? 1. : 0.;
    const Q Brush(V::ForwardVector,FMath::DegreesToRadians(Side*Shape*(13*After-8*Before)));
    Q R=Brush*Sample.Racket(Side);
    UpperBody Body(*Clip,Sample,R);
    if (Raw) OriginalLegs(P,Sample,Landing,W);
    else
    {
        const V Travel=G.Player-Landing+(Sample[0]-Impact[0])*(1-.85*Race);
        const double Angle=Flat ? -.025 : Loop ? -.16 : -.094;
        Warp(Body,R,*Clip,Target+Travel-P.Hip,Angle,-Side*G.Aim.Y*.08,Spring);
        P.HitWeight=Zone(-6.,-.85,.85,5.4,T)*W;
        if (P.HitWeight>0.)
        {
            const auto Delivery=SwingIntent::Plan(Type,Charge,Released ? G.Error : 0.,G.Balance,
                Target-Landing+V(BallRadius,0,0),Side);
            const V Recorded=Clip->Velocity*Speed;
            const double Through=FMath::Clamp(Delivery.Forward,Recorded.X*.68,Recorded.X*1.37);
            const double Lateral=Recorded.Y*.7+G.Aim.Y*Through*.12;
            const V Tangent(Through,Lateral,Through*Delivery.Lift);
            const double Seconds=T/60.;
            const V Curvature=Sample.Strings()-Clip->Reach-Recorded*Seconds;
            const double Follow=.46+.54*Ramp(.25,2.9,FMath::Abs(T));
            const double Energy=(G.ModelStroke ? 1. : .7)*(1.-Ramp(1.,4.2,FMath::Abs(T)));
            P.StringPath=Target+FMath::Lerp(Recorded,Tangent,Energy)*Seconds+Curvature*Follow;
        }
    }
    const V Offset=V(2*After,-Side*4*After,6*After-7*Before)*Shape;
    P.Capture=W;
    const V Lean=Body.Spine;
    const V OrigChest=P.Chest;
    const V Spine=Arc((P.Head-OrigChest).GetSafeNormal(),Lean.GetSafeNormal(),W);
    P.Chest=P.Hip+Spine*48;
    P.Head=P.Chest+Arc(Spine,(Sample[1]-Sample[2]).GetSafeNormal(),W*.24)*22;
    P.Turn=BlendYaw(P.Turn,Body.Yaw,W);
    const double Gaze=FMath::Clamp(Sample[3].Rotation().Yaw,-72.,72.);
    P.Look=BlendYaw(P.Look,Gaze,W*.73);
    const Q Previous=FRotationMatrix::MakeFromXZ(P.Axis,P.Face).ToQuat();
    const Q SourceBasis=FRotationMatrix::MakeFromZY(Lean,Body.Shoulders[1]-Body.Shoulders[0]).ToQuat();
    const Q GameBasis=FRotationMatrix::MakeFromZY(OrigChest-P.Hip,P.Shoulders[1]-P.Shoulders[0]).ToQuat();
    const Q Common=Q::Slerp(GameBasis,SourceBasis,W);
    const Q FromGame=Common*GameBasis.Inverse();
    const Q FromSource=Common*SourceBasis.Inverse();
    auto Reach=[&](V Game,V Recorded)
    {
        const V A=FromGame.RotateVector(Game-OrigChest);
        const V B=FromSource.RotateVector(Recorded-Lean);
        const V ArcPoint=Arc(A.GetSafeNormal(),B.GetSafeNormal(),W)*FMath::Lerp(A.Size(),B.Size(),W);
        return P.Chest+FMath::Lerp(FMath::Lerp(A,B,W),ArcPoint,.8);
    };
    const Q Racket=Q::Slerp(FromGame*Previous,FromSource*R,W);
    P.Axis=Racket.GetAxisX();
    P.Face=Racket.GetAxisZ();
    P.Hands[1]=Reach(P.Hands[1],Body.Palm+Offset);
    P.Racket=P.Hands[1]+P.Axis*Racquet::PalmToCenter;
    P.SupportGrip=FMath::Lerp(P.SupportGrip,Back ? 1. : 0.,W);
    P.GripRoll=BlendYaw(P.GripRoll,Clip->PalmRoll[1],W);
    P.GripDiagonal=FMath::Lerp(P.GripDiagonal,Clip->Diagonal[1],W);
    P.TopRoll=BlendYaw(P.TopRoll,Clip->PalmRoll[0],W);
    P.TopDiagonal=FMath::Lerp(P.TopDiagonal,Clip->Diagonal[0],W);
    if (Back)
        P.Hands[0]=FMath::Lerp(P.Hands[0],P.Hands[1]+P.Axis*9.5,P.SupportGrip);
    else
    {
        const V Out=(Sample[11]-Sample[10]).GetSafeNormal();
        P.Hands[0]=Reach(P.Hands[0],Body.Wrist[0]+Out*10.48);
        const V Knuckles=(Sample[20]-Sample[11]).GetSafeNormal();
        const V Curl=(Out^Knuckles).GetSafeNormal();
        const V Balance=V::VectorPlaneProject(V(-.25,1,-.64),Out).GetSafeNormal();
        P.FreePalm=Arc(P.FreePalm.GetSafeNormal(),(Balance-Curl*.3).GetSafeNormal(),W);
    }
    for (int i=0;i<2;++i)
    {
        const V Direction=(Body.Wrist[i]-Body.Shoulders[i]).GetSafeNormal();
        const V Pole=FromGame.RotateVector(P.Elbows[i]-P.Shoulders[i]);
        P.Shoulders[i]=P.Chest+FMath::Lerp(FromGame.RotateVector(P.Shoulders[i]-OrigChest),
            FromSource.RotateVector(Body.Shoulders[i]-Lean),W);
        P.Elbows[i]=P.Shoulders[i]+Pole;
        P.ArmPlane[i]=Body.Pole[i];
        P.CapturedUpper[i]=FromSource.RotateVector(Body.Biceps[i]);
        P.CapturedBend[i]=Body.Bend[i];
        const V End=Back || i ? P.Hands[i]-Racket.RotateVector(GripOffset(*Clip,i)) : P.Hip+Body.Wrist[i];
        const V Corrected=(End-P.Shoulders[i]).GetSafeNormal();
        P.ArmPlane[i]=Q::FindBetweenNormals(Direction,Corrected).RotateVector(P.ArmPlane[i]);
        if (!i && !Back)
        {
            const V Arm=(P.Hands[0]-P.Shoulders[0]).GetSafeNormal();
            P.ArmPlane[0]=Q::FindBetweenNormals(Corrected,Arm).RotateVector(P.ArmPlane[0]);
        }
    }
}
}
