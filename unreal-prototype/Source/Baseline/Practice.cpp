#include "Practice.h"

namespace Tennis
{
FVector Practice::Target() const
{
    if (!Rallying) return {925+Aim.X*215,Aim.Y*350,0};
    const double Cross=Assist ? FMath::SmoothStep(50.,290.,-Contact.Y*Aim.Y) : 0.;
    const double Angle=Cross*FMath::SmoothStep(.45,.95,FMath::Abs(Aim.Y));
    return {930+Aim.X*165-Angle*155,Aim.Y*(332+Angle*48),0};
}

void Practice::Predict()
{
    Path.Reset(740);
    Path.Add(B.P);
    Ball Copy=B;
    FirstBounce=0;
    while (Path.Num()<960 && Copy.P.X>-1500 && Copy.Bounces<2)
    {
        const Event Event=Copy.Advance();
        if (Event==Event::Net) break;
        if (Event==Event::Bounce && !FirstBounce) FirstBounce=Path.Num();
        Path.Add(Copy.P);
    }
}

void Practice::Plan()
{
    if (Rallying)
    {
        PlanRally();
        return;
    }
    double Best=1.e9;
    const FVector Predicted=Player+Velocity*.14;
    for (int i=FirstBounce+1;i<Path.Num()-1;i+=3)
    {
        const FVector P=Path[i];
        if (P.X < -1340 || P.X > -650 || P.Z<38 || P.Z>152) continue;
        const int Wing=P.Y>=Predicted.Y ? 1 : -1;
        const FVector Goal(P.X-50,P.Y-(Wing>0 ? 99 : -81),0);
        const double TimeLeft=(i-Frame)*Step;
        const double Rush=FMath::Max(0.,FVector::Dist2D(Goal,Predicted)-400*TimeLeft);
        const double Score=FMath::Abs(Goal.X-Predicted.X)+.6*FMath::Abs(P.Z-102)
            +4*FMath::Max(0.,FMath::Abs(P.Z-98)-40)+.45*Rush;
        if (Score>=Best) continue;
        Best=Score;
        HitFrame=i;
        Setup=Goal;
        Contact=P;
        Side=Wing;
    }
    ReleaseIn=ContactIn()-Windup;
}

void Practice::PlanRally()
{
    double Best=1.e9;
    const int Previous=HitFrame;
    const int PreviousWing=Side;
    for (int i=FMath::Max(FirstBounce+1,Frame+2);i<Path.Num()-1;i+=2)
    {
        const FVector P=Path[i];
        if (P.X < -1340 || P.X > -650 || P.Z<33 || P.Z>175) continue;
        const double Left=(i-Frame)*Step;
        const FVector Projected=Player+Velocity*FMath::Min(.16,Left);
        for (int Wing : {-1,1})
        {
            const FVector Goal(P.X-50,P.Y-(Wing>0 ? 99 : -81),0);
            const double Travel=FVector::Dist2D(Goal,Projected);
            const double Rush=FMath::Max(0.,Travel-575*FMath::Max(0.,Left-.14));
            const double Height=FMath::Abs(P.Z-102);
            const double Score=.36*Travel+3*Rush+.62*Height+1.6*FMath::Max(0.,Height-32)
                +2*FMath::Max(0.,FMath::Abs(Goal.Y)-490)
                +(Previous ? .45*FMath::Abs(i-Previous)+(Wing==PreviousWing ? 0 : 15) : 0);
            if (Score>=Best) continue;
            Best=Score;
            HitFrame=i;
            Side=Wing;
            Contact=P;
            Setup=Goal;
        }
    }
    ReleaseIn=ContactIn()-Windup;
}

void Practice::Feed()
{
    const auto Pick=[this](Setting Key,int Options)
    {
        const int Value=Settings.Get(Key);
        return Value==Options ? Random.RandRange(0,Options-1) : Value;
    };
    const int Location=Pick(Setting::Placement,6);
    const double Offsets[]={FeedNumber%2 ? -81. : 99.,99,-81,0,425,-425};
    const double Lengths[]={760,520,990}, Speeds[]={2080,1760,2550}, Rotations[]={42,236,-127};
    const double Depth=Lengths[Pick(Setting::Depth,3)];
    const double Spin=Rotations[Pick(Setting::Spin,3)];
    const bool High=Pick(Setting::Flight,2)!=0;
    double Speed=Speeds[Pick(Setting::Pace,3)]*(High ? .86 : 1.);
    const FVector From(1120,0,High ? 175 : 125);
    FVector To(-Depth,Offsets[Location]*(1120+Depth)/2320,0);
    Frame=HitFrame=0;
    Anticipation=RunOut=0;
    for (int Try=0;Try<8;++Try)
    {
        B=Ball::Launch(From,To,Speed,Spin,Conditions::From(Settings));
        Predict();
        if (FirstBounce)
        {
            Plan();
            if (HitFrame>FirstBounce) break;
            To.X=FMath::Lerp(To.X,-775.,.55);
            Speed=FMath::Lerp(Speed,2060.,.4);
        }
        else Speed*=.92;
    }
    ++FeedNumber;
    State=Phase::Incoming;
    Feedback.Reset();
    Pace=0;
    Landed=Holding=Committed=Chase=Released=false;
    Load=Charge=0;
    Swing=1;
    Aim=FVector::ZeroVector;
    Return=Stroke(Settings.Get(Setting::Return));
}

void Practice::Toggle()
{
    Automatic=!Automatic;
    if (Automatic) Feed();
    else
    {
        State=Phase::Free;
        Holding=Committed=Landed=Chase=Released=false;
        Feedback.Reset();
        Swing=1;
        Load=Charge=0;
        Contact=Player+FVector(50,100,100);
        Side=1;
        Anticipation=RunOut=0;
    }
}

void Practice::Press()
{
    if (Holding || Swing<Duration+.64 || (State!=Phase::Incoming && State!=Phase::Free)) return;
    if (State==Phase::Free) Side=PreviousStick.Y<-.4 ? -1 : 1;
    else if (!Rallying || ReleaseIn>.26) Plan();
    Holding=true;
    Released=false;
    Charge=0;
    Aim=FVector::ZeroVector;
    Return=Stroke(Settings.Get(Setting::Return));
    IgnoreStick=!Rallying && PreviousStick.Size2D()>.4;
    const FVector Gap=Setup-Player;
    Chase=State==Phase::Incoming && (Gap.Size2D()<108 ||
        (Velocity.Size2D()>85 && (Velocity|Gap.GetSafeNormal2D())>Velocity.Size2D()*.58));
    Carry=Velocity;
    if (Rallying)
    {
        Chase=true;
        UnassistedVelocity=Velocity;
        CarryDistance=0;
    }
}

void Practice::Release()
{
    if (!Holding) return;
    Holding=false;
    Swing=0;
    Grace=.22;
    Released=State==Phase::Incoming && HitFrame && FirstBounce;
    Error=-ReleaseIn;
    if (Rallying && FMath::Abs(Error)>=.16)
        MissReason=Error<0 ? TEXT("Early release") : TEXT("Late release");
    Committed=State==Phase::Incoming && FMath::Abs(Error)<(Rallying ? .16 : .126) &&
        (!Rallying || HitFrame>Frame);
    Duration=Committed ? FMath::Max(Step,Windup-Error) : Windup;
    if (!Committed)
    {
        if (Rallying && MissReason.IsEmpty()) MissReason=TEXT("Late release");
        Contact=Player+FVector(50,Side>0 ? 99. : -81.,100);
    }
}

void Practice::Finish(const TCHAR* Message)
{
    Feedback=Message;
    State=Phase::Result;
    ResultTime=0;
    Holding=Committed=Chase=false;
    ++Attempts;
}

SwingIntent SwingIntent::Plan(Stroke Type,double Power,double TimingError,double Balance,FVector Reach,int Wing)
{
    const double Low=FMath::SmoothStep(10.,63.,94.-Reach.Z);
    const double High=FMath::SmoothStep(7.,63.,Reach.Z-103.);
    const double Gap=FMath::Abs(Reach.Y-(Wing>0 ? 99 : -81));
    const double Spacing=FMath::Max(FMath::SmoothStep(6.,61.,Gap),
        FMath::SmoothStep(8.,39.,FMath::Abs(Reach.X-50.)));
    const double Rushed=FMath::SmoothStep(Green*.6,.164,FMath::Abs(TimingError));
    const double Load=FMath::Clamp(Power,0.,1.);
    const double Transfer=(.77+.23*Balance)*(1.-.2*Spacing-.11*Rushed)*(1.-.12*Low-.06*High);
    const double Up=.24*Low-.12*High;
    switch (Type)
    {
    case Stroke::Flat:  return {(1040.+1240.*Load)*Transfer,.16+Up};
    case Stroke::Slice: return {(835.+660.*Load)*Transfer,-.39+.13*Low-.1*High};
    case Stroke::Loop:  return {(680.+680.*Load)*Transfer,.86+.18*Low-.21*High};
    default:            return {(950.+1080.*Load)*Transfer,.39+Up};
    }
}

bool Practice::OutsideStrikeZone(FVector Reach) const
{
    const double Width=Reach.Y*Side;
    if (Rallying)
        return Width>149 || Width<15 || FMath::Abs(Reach.X-50)>38 || Reach.Z>175 || Reach.Z<28;
    return FMath::Abs(Width-(Side>0 ? 99 : 81))>27 || Reach.Z>162 || Reach.Z<28 || FMath::Abs(Reach.X-50)>23;
}

Event Practice::Strike()
{
    Committed=false;
    const FVector Reach=B.P-Player;
    const double Stretch=FMath::Abs(Reach.Y-(Side>0 ? 99 : -81));
    if (B.Bounces!=1 || OutsideStrikeZone(Reach))
    {
        const bool Wide=FMath::Abs(Reach.Y)>149 || Reach.Y*Side<15;
        MissReason=Reach.Z>175 ? TEXT("Too high") : Reach.Z<28 ? TEXT("Too low") :
            Wide ? (Reach.Y>0 ? TEXT("Move right") : TEXT("Move left")) :
            Reach.X>50 ? TEXT("Move forward") : TEXT("Move back");
        Finish(TEXT("Move into position"));
        return Event::Miss;
    }
    Contact=B.P;
    SpeedAtHit=Velocity.Size2D();
    RunOut=FMath::SmoothStep(85.,210.,FMath::Abs(Velocity.Y))*FMath::Sign(Velocity.Y);
    ImpactBalance=Balance;
    ContactHeight=Reach.Z;
    Rescued=Rallying && (Stretch>27 || FMath::Abs(Reach.X-50)>23 || FMath::Abs(Error)>.126);
    const double Timing=Rallying ? 1-FMath::SmoothStep(Green,.17,FMath::Abs(Error)) :
        FMath::Clamp(1-FMath::Abs(Error)/.165,0.,1.);
    const double Difficulty=FMath::Clamp((FMath::Abs(Reach.Z-105)-25)/65,0.,1.);
    const double Control=Timing*(.64+.36*Balance)*(1-.26*Difficulty-.008*Stretch);
    const bool Slice=Return==Stroke::Slice;
    const double Brush=Slice ? -1 : Return==Stroke::Flat ? .22 : 1;
    Delivery=SwingIntent::Plan(Return,Charge,Error,Balance,Reach,Side);
    const double Rotation=ModelStroke ? FMath::Clamp(Delivery.Forward*Delivery.Lift*.29,-210.,320.)*(.8+.2*Control) :
        Brush*(92+Control*(75+Charge*94));
    FVector To=Target();
    if (Assist)
    {
        const double Quality=Timing*FMath::Clamp(1.-Stretch/105.,0.,1.);
        To.Y=FMath::Lerp(Aim.Y*304,To.Y,Quality);
        To.X=FMath::Lerp(930+Aim.X*165,To.X,Quality);
    }
    To.Y+=Error*(Rallying ? 620*(1-Timing) : 620)*Side;
    To.X-=100*(1-Control);
    const FVector Normal=(To-B.P).GetSafeNormal2D();
    // Normal rebound off a moving string bed; incoming pace also powers a short block.
    const double Closing=FMath::Max(0.,-(B.V|Normal));
    const double RacketSpeed=(ModelStroke ? Delivery.Forward : (870+Charge*1320*Control)*(Slice?.76:1.))+(Velocity|Normal)*.28;
    const double Rebound=.36*Closing+1.36*RacketSpeed;
    const double MinimumFlight=(Slice ? .91 : Return==Stroke::Flat ? .65 : .7)+.15*Difficulty;
    double Speed=Return==Stroke::Loop ? FVector::Dist2D(B.P,To)/1.64 :
        FMath::Clamp(Rebound,1330.,FMath::Max(1330.,FVector::Dist2D(B.P,To)/MinimumFlight));
    if (ModelStroke)
    {
        const double Distance=FVector::Dist2D(B.P,To);
        if (Return==Stroke::Loop)
        {
            // Bias weak loops toward the range speed so a slower swing doesn't require a towering lob.
            const double RangeSpeed=FMath::Sqrt(981.*Distance);
            Speed=FMath::Lerp(RangeSpeed,Rebound,Rebound<RangeSpeed ? .2 : .5);
        }
        else Speed=FMath::Clamp(Rebound,Distance/1.28,Distance/MinimumFlight);
    }
    else if (Rallying && Return!=Stroke::Loop)
    {
        const double Distance=FVector::Dist2D(B.P,To);
        const double Drive=(Slice ? 2350 : Return==Stroke::Flat ? 3210 : 2970)*(.79+.31*Charge);
        Speed=FMath::Clamp(.84*Drive*(.8+.2*Control)+.16*Rebound,Distance/1.10,Distance/MinimumFlight);
    }
    const FVector Tangent=FVector::UpVector^Normal;
    const FVector IncomingSlip=FVector::VectorPlaneProject(B.V+(B.Spin^(-Normal*BallRadius)),Normal);
    const FVector IncomingSpin=B.Spin;
    B=Ball::Launch(B.P,To,Speed,Rotation,B.Court);
    if (Rallying && Return!=Stroke::Loop)
    {
        // Trade pace for clearance on low pickups rather than driving straight into the tape.
        for (int Try=0;Try<5;++Try)
        {
            Ball Probe=B;
            for (int i=0;i<120 && Probe.P.X<0;++i) Probe.Fly(1./120);
            if (Probe.P.Z>111+8*Control || Speed<=1750) break;
            Speed*=.93;
            B=Ball::Launch(B.P,To,Speed,Rotation,B.Court);
        }
    }
    B.V+=IncomingSlip*(.025+.052*(1-Control));
    B.Spin+=IncomingSpin*.042+FVector::UpVector*((Velocity|Tangent)*.06+Error*180);
    B.V.Z+=B.V.Z*.05*(1-Control)+.03*B.V.Size2D()*Error;
    Pace=B.V.Size()*.036;
    Feedback=FMath::Abs(Error)<(Rallying ? Green : .036) ? TEXT("Clean") : Error<0 ? TEXT("Early") : TEXT("Late");
    if (Rescued) Feedback=TEXT("Rescued");
    State=Phase::Outgoing;
    return Event::Hit;
}

Event Practice::Tick(FVector Stick)
{
    Time+=Step;
    Grace=FMath::Max(0.,Grace-Step);
    if (State==Phase::Incoming && !Committed && Swing>Duration+.64)
    {
        const double Lead=ReleaseIn+Windup;
        const double Read=FMath::SmoothStep(0.,.46,.96-Lead);
        const double Room=1-FMath::SmoothStep(170.,355.,FVector::Dist2D(Setup,Player));
        const double Intent=Assist && !Holding ? FMath::SmoothStep(65.,210.,Side*Velocity.Y) : 1.;
        const double TargetTurn=Side*Read*Room*Intent;
        Anticipation+=FMath::Clamp(TargetTurn-Anticipation,-Step*4,Step*4);
    }
    else if (!Committed && Swing>Duration+.26)
        Anticipation=FMath::Sign(Anticipation)*FMath::Max(0.,FMath::Abs(Anticipation)-Step*3);
    if (Holding)
    {
        if (IgnoreStick && (Stick.Size2D()<.25 || (Stick|Carry)<=0)) IgnoreStick=false;
        Charge=FMath::Min(1.,Charge+Step/.68);
        Aim=FMath::Lerp(Aim,IgnoreStick ? FVector::ZeroVector : Stick,.075);
        Load=Charge;
    }
    else if (Swing>Duration+.29) Load=FMath::Max(0.,Load-Step*3);
    PreviousStick=Stick;
    Move(Stick);
    Footwork();
    Swing+=Step;
    if (State==Phase::Free) return Event::None;
    if (State==Phase::Result)
    {
        ResultTime+=Step;
        if (Landed && B.P.X<1820) B.Advance();
        if (ResultTime>1.35 && Automatic) Feed();
        return Event::None;
    }
    if (Rallying && State==Phase::Outgoing) return Event::None;
    const Event E=B.Advance();
    if (E==Event::Net)
    {
        Finish(TEXT("Net"));
        return E;
    }
    if (State==Phase::Outgoing)
    {
        if (E==Event::Bounce)
        {
            Landing=B.Bounce;
            const bool Good=Landing.X>0 && Landing.X<=Baseline+BallRadius && FMath::Abs(Landing.Y)<=Sideline+BallRadius;
            if (Good) ++In;
            Landed=true;
            Finish(Good ? TEXT("In") : TEXT("Out"));
        }
        return E;
    }
    ++Frame;
    if (Rallying && (!HitFrame || !FirstBounce || Frame>HitFrame+12 || B.Bounces>=2))
    {
        if (HitFrame && FirstBounce) ReleaseIn=ContactIn()-Windup;
        if (B.Bounces>=2 || B.P.X < -1750 || Frame>960) return Event::Miss;
        return E;
    }
    if (!Holding && Swing>.8 && Frame%12==0 && ReleaseIn>.3) Plan();
    ReleaseIn=ContactIn()-Windup;
    if (Committed && Frame>=HitFrame) return Strike();
    if (Frame>HitFrame+12 || B.Bounces>=2)
    {
        Finish(Swing<.55 ? (Error<0 ? TEXT("Early") : TEXT("Late")) :
            Holding ? TEXT("Late") : TEXT("Hold A, then release"));
        return Event::Miss;
    }
    return E;
}
}
