#include "Athlete.h"

namespace Tennis
{
namespace
{
struct ShotShape
{
    double ControlSpeed, DriveSpeed, Spin, Brush, Depth, Width, Net;
};

constexpr ShotShape Shapes[]={
    {2320,3570,146,135,964,377,45},
    {2570,4020, 42, 51,981,371,25},
    {1900,2740,-91,-76,888,347,31},
    {1260,1580,105, 97,959,291,238}
};

double Turn(const Practice& G)
{
    if (!G.Path.IsValidIndex(G.HitFrame-1)) return 0.;
    const FVector Incoming=(G.Path[G.HitFrame-1]-G.Contact).GetSafeNormal2D();
    const FVector Outgoing=(FVector(930,G.Aim.Y*382,0)-G.Contact).GetSafeNormal2D();
    return FMath::SmoothStep(.08,.48,(Outgoing-Incoming).Size2D());
}

Ball LaunchTo(const Practice& G,FVector Target,double Speed,double Spin,double Sidespin,double Clearance)
{
    Ball Arc;
    for (int Attempt=0;Attempt<7;++Attempt)
    {
        Arc=Ball::Launch(G.Contact,Target,Speed,Spin,G.B.Court,Sidespin);
        if (Speed<=1380 || G.Return==Stroke::Lob) break;
        Ball Test=Arc;
        for (int I=0;I<135 && Test.P.X<0;++I) Test.Fly(1./120.);
        const double Margin=Test.P.Z-BallRadius-91.4-15.6*FMath::Square(Test.P.Y/640.);
        if (Margin>=Clearance) break;
        Speed*=FMath::Clamp(1.-.0021*(Clearance-Margin),.887,.973);
    }
    return Arc;
}
}

FVector TennisAthlete::Target(const Practice& G) const
{
    const auto& Shape=Shapes[int(G.Return)];
    const bool Lob=G.Return==Stroke::Lob;
    const bool Touch=G.Controlled || (G.Holding && Held<.153);
    const double Aim=FMath::Clamp(G.Aim.Y,-1.,1.);
    const double Forward=FMath::Clamp(G.Aim.X,-1.,1.);
    const double Across=FMath::SmoothStep(.47,.99,FMath::Abs(Aim));
    const double Cross=FMath::SmoothStep(15.,278.,-G.Contact.Y*Aim);
    const double Pressure=FMath::Max(Plan.TravelWeight,FMath::SmoothStep(.74,1.15,Plan.Demand));
    const double Angle=Lob ? 0. : Across*(Touch ? .81+.19*Cross : .16+.54*Cross);
    const double Margin=G.Assist ? G.Help().Margin : 0.;
    const double Depth=Shape.Depth+(Lob ? 128. : 184.)*Forward-Angle*(Touch ? 316. : 201.)-
        (Touch && !Lob ? 53. : 0.)-Margin*FMath::Max(0.,Forward);
    const double Redirect=1.-Pressure*Turn(G)*(Touch ? .12 : .23);
    const double Width=Shape.Width+Angle*25.-Margin;
    return {FMath::Clamp(Depth,423.,1151.),Width*Aim*Redirect,0};
}

void TennisAthlete::StrikePath(Practice& G) const
{
    const auto& Shape=Shapes[int(G.Return)];
    const FVector Reach=G.Contact-G.Player;
    const FVector Delta=Reach-Plan.PredictedReach;
    const double Gap=Delta.Y*G.Side;
    const double Spacing=FMath::SmoothStep(7.,45.,Delta.Size2D());
    const double Height=FMath::SmoothStep(26.,75.,FMath::Abs(Reach.Z-97.));
    const bool Slice=G.Return==Stroke::Slice, Lob=G.Return==Stroke::Lob, Flat=G.Return==Stroke::Flat;
    const double Residual=G.TimingResidual();
    const double Timing=Residual/(G.GreenTime()*.85);
    const double Rush=FMath::SmoothStep(.53,1.88,FMath::Abs(Timing));
    const double Unsteady=FMath::Clamp(1.-G.Balance,0.,1.);
    const double Technique=G.Assist ? G.Help().Technique*.01 : .56;
    const double Running=FMath::SmoothStep(98.,490.,G.Velocity.Size2D());
    const double Stretch=Plan.Form==StrokeForm::Stretch ? 1. : Spacing;
    const double Short=Plan.Form==StrokeForm::Block ? 1. : Plan.Form==StrokeForm::Crowded ? .72 : 0.;
    const double Control=FMath::Clamp(1.-.39*Stretch-.30*Rush-.23*Running-.12*Height-.20*Unsteady,.16,1.);
    const double Transfer=FMath::Clamp(.42+.46*Control+.12*Plan.Load-.26*Short,.18,1.);
    const double Potential=G.Controlled ? .12 : FMath::SmoothStep(.05,.96,G.Charge);
    const double Drive=Potential*Transfer*(1.-.48*Rush);
    const double Lift=1.-FMath::SmoothStep(15.,65.,Reach.Z);
    const double Spin=Shape.Spin+Shape.Brush*Drive;
    const double Redirect=Turn(G);
    const double Attack=FMath::SmoothStep(75.,141.,Reach.Z)*(1.-Running);
    const double Early=FMath::SmoothStep(.04,.34,-G.FromApex());
    const double Take=FMath::Clamp((G.B.V.Size2D()-1190.)*.14,-115.,105.);
    const double Adjustment=Lob ? 0. : Take+124.*Early+118.*Attack-162.*Redirect*Unsteady-247.*Lift;
    const double Edge=FMath::SmoothStep(.56,.99,FMath::Abs(G.Aim.Y));
    const double Wide=Edge*(.05+.073*Redirect+.08*Unsteady);
    const double Cost=Flat ? Wide+.14*Lift : Lob || Slice ? 0. : Wide*.55;
    const double Speed=FMath::Lerp(Shape.ControlSpeed,Shape.DriveSpeed,Drive)*(1.-Drive*Cost)+Adjustment;
    const double Clearance=Shape.Net+(G.Controlled ? 23. : 0.)+24.*Running+17.*Stretch-13.*Drive;
    const double SideSpin=Slice ? G.Side*(41.+51.*Drive) : 0.;
    const FVector Goal=Target(G);
    const Ball Intent=LaunchTo(G,Goal,Speed,Spin,SideSpin,Clearance);
    auto R=RacketImpact::Solve(G.B,Intent,G.Side);
    R.Residual=Residual;
    const double Risk=(Flat ? 1.2 : Lob ? .72 : Slice ? .91 : .86)*(.70+.53*Potential)*(1.16-.49*Technique);
    const double Pull=FMath::Sign(Timing)*Rush;
    const double Jam=-FMath::Sign(Gap)*Spacing;
    const double Drift=G.Velocity.Y/592.;
    const double Yaw=Risk*(G.Side*(.069*Pull+.030*Jam)+.023*Drift*(.5+Redirect));
    const double Pitch=Risk*(.032*Pull+.016*Jam+.012*(Unsteady+Stretch)-.006*Height);
    const FQuat Twist=FQuat(FVector::UpVector,Yaw)*FQuat((FVector::UpVector^R.Normal).GetSafeNormal(),-Pitch);
    R.Normal=Twist.RotateVector(R.Normal);
    const double Loss=(.063*Stretch+.045*Rush+.035*Height+.022*Unsteady)*(1.-.45*Technique);
    R.Velocity=(Twist.RotateVector(R.Velocity)*(1.-Loss)+G.Velocity*(Lob ? .018 : .083)).GetClampedToMaxSize(3650.);
    const auto& C=G.Settings.Athletes->Clips[Plan.Shot];
    const FVector Axis=FVector::VectorPlaneProject(C.Shaft,R.Normal).GetSafeNormal();
    const double Tilt=FMath::Clamp((Reach.Z-101.)/130.,-.54,.59);
    const FVector Along=FVector::CrossProduct(FVector::UpVector,R.Normal).GetSafeNormal()*G.Side;
    const FVector Raised=Along*FMath::Sqrt(1.-Tilt*Tilt)+(R.Normal^Along)*(G.Side*Tilt);
    R.Axis=FMath::Lerp(Axis,Raised,.57).GetSafeNormal();
    const FVector Vertical=(R.Normal^R.Axis)*G.Side;
    FVector Offset=R.Axis*(Gap*.19+Delta.X*.067)+Vertical*(FMath::Clamp(Timing,-3.,3.)*3.6+2.1*Unsteady+Height);
    const double Adjust=(G.Assist ? G.Help().Centre : 5.)*(.46+.54*G.Balance);
    Offset-=Offset.GetClampedToMaxSize(Adjust);
    R.Offset=Offset.Size();
    R.Centre=G.Contact-R.Normal*BallRadius-Offset;
    G.Racket=R;
    G.Delivery={R.Velocity.Size2D(),R.Velocity.Z/FMath::Max(1.,R.Velocity.Size2D())};
    G.Quality=Control*(1.-.6*FMath::SmoothStep(1.,12.,R.Offset));
    G.Rescued=G.Quality<.55 || Stretch>.6 || Short>.5;
    G.Feedback=Stretch>.53 ? (Gap<0 ? TEXT("Jammed") : TEXT("Stretched")) :
        Rush>.52 ? (Residual<0 ? TEXT("Early") : TEXT("Late")) :
        Short>.56 ? TEXT("Blocked") : Running>.43 ? TEXT("On the run") :
        G.Controlled ? TEXT("Control") : Slice ? TEXT("Slice") : Lob ? TEXT("Lob") :
        Drive>.71 && Control>.78 ? TEXT("Clean drive") :
        Early>.67 ? TEXT("On the rise") : TEXT("Clean");
}
}
