#include "Athlete.h"

namespace Tennis
{
namespace
{
// kg, cm and kg cm² about the racket's centre of mass.
constexpr double RacketMass=.30, BalanceToStrings=18., SwingInertia=120., TwistInertia=15.;
constexpr double Restitution=.83, TangentialRestitution=.44, Grip=.56;

double NormalResponse(double Along,double Across)
{
    const double InverseMass=1./RacketMass+Along*Along/SwingInertia+Across*Across/TwistInertia;
    return (1.+Restitution)/(1.+BallMass*InverseMass);
}

double TangentResponse(double Ratio) { return (1.+TangentialRestitution)/(1.+Ratio+1./BallInertia); }

// Only the component perpendicular to the lever arm turns the frame in the string plane.
FVector TangentImpulse(FVector Slip,FVector Lever,bool Inverse=false)
{
    const double Radial=TangentResponse(BallMass/RacketMass);
    const double Turning=TangentResponse(BallMass*(1./RacketMass+Lever.SizeSquared()/(SwingInertia+TwistInertia)));
    const FVector Axis=Lever.GetSafeNormal();
    const FVector Along=Axis*(Slip|Axis);
    if (Inverse) return Along/Radial+(Slip-Along)/Turning;
    return Along*Radial+(Slip-Along)*Turning;
}

FVector Shaft(FVector Normal,int Side,double Height)
{
    const FVector Along=(FVector::UpVector^Normal).GetSafeNormal()*Side;
    const double Tilt=FMath::Clamp((Height-100.)/125.,-.56,.60);
    return Along*FMath::Sqrt(1.-Tilt*Tilt)+(Normal^Along)*(Side*Tilt);
}

}

RacketImpact RacketImpact::Solve(const Ball& Incoming,const Ball& Intended,int Side)
{
    RacketImpact R;
    R.Intended=Intended;
    R.IncomingPace=Incoming.V.Size()*.036;
    R.IncomingSpin=(Incoming.Spin|(FVector::UpVector^Incoming.V.GetSafeNormal2D()))*30/PI;
    const FVector Delta=Intended.V-Incoming.V;
    const FVector Turn=(Intended.Spin-Incoming.Spin)*(BallInertia*BallRadius);
    // Invert the centred impulse to find a face and swing, including the slip at the back of the ball.
    R.Normal=Delta.GetSafeNormal();
    for (int I=0;I<8;++I) R.Normal=(Delta-(R.Normal^Turn)).GetSafeNormal();
    const FVector Arm=-BallRadius*R.Normal;
    const FVector Surface=Incoming.V+(Incoming.Spin^Arm);
    const FVector Along=R.Normal*(Delta|R.Normal);
    const FVector Lever=Shaft(R.Normal,Side,Incoming.P.Z)*BalanceToStrings;
    R.Velocity=Surface+Along/NormalResponse(BalanceToStrings,0.)+TangentImpulse(Delta-Along,Lever,true);
    return R;
}

bool RacketImpact::Apply(Ball& Incoming) const
{
    const FVector Arm=-BallRadius*Normal;
    const FVector Local=Incoming.P+Arm-Centre;
    const FVector Across=Normal^Axis;
    const double Radius2=FMath::Square((Local|Axis)/Racquet::InnerLong)+FMath::Square((Local|Across)/Racquet::InnerShort);
    if (Radius2>1. || FMath::Abs(Local|Normal)>.1) return false;

    const FVector Relative=Velocity-Incoming.V-(Incoming.Spin^Arm);
    const double Closing=Relative|Normal;
    if (Closing<=0) return false;
    const FVector Lever=Axis*BalanceToStrings+Local;
    const double Rebound=Closing*NormalResponse(Lever|Axis,Lever|Across);
    const FVector Slip=Relative-Normal*Closing;
    const FVector Kick=TangentImpulse(Slip,Lever).GetClampedToMaxSize(Grip*Rebound);
    Incoming.V+=Normal*Rebound+Kick;
    Incoming.Spin+=(Arm^Kick)/(BallInertia*BallRadius*BallRadius);
    Incoming.Bounces=0;
    Incoming.Bounce=FVector::ZeroVector;
    Incoming.NetClearance=0;
    return true;
}

double Practice::TimingResidual() const
{
    const double Correction=Assist ? .01*Help().Timing : .50;
    return Error-FMath::Clamp(Error*Correction,-.08,.08);
}

void Practice::PlanRacket()
{
    if (Settings.Athletes) return Motion.StrikePath(*this);
    const FVector Reach=B.P-Player;
    const bool Slice=Return==Stroke::Slice, Flat=Return==Stroke::Flat, Lob=Return==Stroke::Lob;
    const double Residual=TimingResidual();
    const double PhaseError=2.*Residual/WindowScale();
    const double Timing=FMath::Clamp(PhaseError/.15,-1.6,1.45);
    const double Rush=FMath::SmoothStep(.035,.16,FMath::Abs(PhaseError));
    const double Unsteady=FMath::Clamp(1.-Balance,0.,1.);
    const double Gap=Side*Reach.Y-(Side>0 ? 99 : 81);
    const double Spacing=SwingIntent::SpacingError(Reach,Side);
    const double Height=FMath::SmoothStep(23.,76.,FMath::Abs(Reach.Z-105));
    const double Technique=Assist ? .01*Help().Technique : .55;
    const double Power=Controlled ? FMath::Min(.43,Charge*.7) : Charge;
    const double Block=BlockWeight();
    // Blocking lets the arm extend or tuck without the space needed for a full swing.
    const double Adjustment=.25*Block*Gap;
    const FVector SwingReach=Reach-FVector(0,Side*Adjustment,0);
    Delivery=SwingIntent::Plan(Return,Power,PhaseError,Balance,SwingReach,Side);
    // Plan from a clean strike. A loss of swing speed at contact cannot retroactively add loft.
    const FVector SetReach(50.,Side>0 ? 99. : -81.,Reach.Z);
    const SwingIntent Plan=SwingIntent::Plan(Return,Power,0.,1.,SetReach,Side);
    FVector To=Target();
    if (Controlled)
    {
        To.X=FMath::Lerp(To.X,815.,.50);
        To.Y*=.78;
    }
    const FVector Forward=(To-B.P).GetSafeNormal2D();
    const double Closing=FMath::Max(0.,-(B.V|Forward));
    const double Distance=FVector::Dist2D(B.P,To);
    const double Rise=FMath::SmoothStep(ApexBand,.30,-FromApex());
    const double Drop=FMath::SmoothStep(ApexBand,.30,FromApex());
    const double ForwardPace=Plan.Forward*(1.-.075*Drop);
    const double Flight=(Slice ? .87 : Flat ? .60 : .66)+.12*Height;
    const double Response=NormalResponse(BalanceToStrings,0.);
    double Speed=.93*FMath::Clamp((Response-1.+.12*Rise-.13*Drop)*Closing+Response*ForwardPace,Distance/1.28,Distance/Flight);
    if (Lob) Speed=FMath::Sqrt(981.*Distance)*(1.035+.205*Power);
    const double Brush=FMath::Clamp(Plan.Forward*Plan.Lift*.29,-240.,340.);
    const double Cut=Slice ? Side*(48.+47.*Power) : 0.;
    Ball Intent=Ball::Launch(B.P,To,Speed,Brush,B.Court,Cut);
    for (int Try=0;!Lob && Try<6 && Speed>1650;++Try)
    {
        Ball Probe=Intent;
        for (int I=0;I<150 && Probe.P.X<0;++I) Probe.Fly(1./120);
        if (Probe.P.Z>(Controlled ? 146. : Flat ? 119. : Slice ? 117. : 132.)) break;
        Speed*=.94;
        Intent=Ball::Launch(B.P,To,Speed,Brush,B.Court,Cut);
    }

    Racket=RacketImpact::Solve(B,Intent,Side);
    Racket.Residual=Residual;
    const double Risk=(.58+.65*Power)*(Flat ? 1.15 : Lob ? .78 : Slice ? .92 : .86);
    const double Pull=FMath::Sign(Timing)*Rush*(1.-.60*Block);
    const double Jam=-FMath::Sign(Gap)*Spacing;
    const double Control=1.25-.55*Technique;
    const double Yaw=Side*Risk*Control*(.072*Pull+.038*Jam+.033*Unsteady);
    const double Pitch=Risk*Control*(.028*Pull+.016*Jam+.011*Unsteady-.007*Height);
    const FVector Lateral=FVector::UpVector^Forward;
    const FQuat Twist=FQuat(FVector::UpVector,Yaw)*FQuat(Lateral,-Pitch);
    Racket.Normal=Twist.RotateVector(Racket.Normal);
    const double Strain=.12*SwingIntent::SpacingError(SwingReach,Side)+.09*Unsteady+.04*Height+.045*Rush;
    const double Transfer=FMath::Sqrt(FMath::Lerp(Delivery.Forward/Plan.Forward,1.,Block+(1.-Block)*Technique));
    Racket.Velocity=Twist.RotateVector(Racket.Velocity)*Transfer+Velocity*(Lob ? .025 : .13);
    Racket.Velocity.Z-=Plan.Forward*Plan.Lift*Strain*(1.-Technique);
    Racket.Velocity=Racket.Velocity.GetClampedToMaxSize(3450.);
    Racket.Axis=Shaft(Racket.Normal,Side,Reach.Z);
    const FVector Vertical=(Racket.Normal^Racket.Axis)*Side;
    const double Miss=FMath::Sign(Reach.X-50.)*FMath::Max(0.,FMath::Abs(Reach.X-50.)-8.);
    const double TimingOffset=Timing*5.8*(1.-.65*Block);
    const double LateralOffset=(Gap-Adjustment)*.19+Miss*.09;
    FVector Offset=Racket.Axis*LateralOffset+Vertical*(TimingOffset+Unsteady*2.2+Height*1.8);
    const double Budget=(Assist ? Help().Centre : 5)*(.42+.58*Balance)*(.68+.32*Power);
    Offset-=Offset.GetClampedToMaxSize(Budget);
    Racket.Offset=Offset.Size();
    Racket.Centre=Contact-BallRadius*Racket.Normal-Offset;
    Quality=(1.-.62*Spacing)*(1.-.53*Rush)*(1.-.77*Unsteady)*(1.-.41*Height)*
        (1.-.5*FMath::SmoothStep(2.,12.,Racket.Offset));
    Rescued=Spacing>.37 || FMath::Abs(Error)>.126 || Quality<.55;
    Feedback=Spacing>.37 ? (Gap<0 ? TEXT("Jammed") : TEXT("Stretched")) :
        Controlled ? TEXT("Rally swing") : FMath::Abs(Error)>.126 ? TEXT("Rescued") :
        FMath::Abs(Error)>=GreenTime() ? (Error<0 ? TEXT("Early") : TEXT("Late")) :
        Racket.Offset>4. ? TEXT("Off centre") : Quality>.89 && Power>.91 && !Slice && !Lob ? TEXT("Crushed") :
        Unsteady>.26 ? TEXT("On the run") : TEXT("Clean");
}

void Practice::ForecastRacket()
{
    if (Settings.Athletes) Motion.Forecast=true;
    if (!Path.IsValidIndex(HitFrame)) return;
    Practice Future=*this;
    while (Future.Frame<HitFrame)
    {
        Future.Move({});
        Future.B.Advance();
        ++Future.Frame;
        Future.Swing+=Step;
    }
    if (Future.B.Bounces!=1 || OutsideStrikeZone(Future.B.P-Future.Player)) return;
    Future.PlanRacket();
    if (Settings.Athletes) Motion.ContactRoot=Future.Player;
    Racket=Future.Racket;
    Delivery=Future.Delivery;
    Feedback=Future.Feedback;
    Quality=Future.Quality;
    Rescued=Future.Rescued;
}
}
