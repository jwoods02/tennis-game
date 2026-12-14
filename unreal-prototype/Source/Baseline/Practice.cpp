#include "Practice.h"

namespace Tennis
{
namespace
{
double SpacingError(FVector Reach,int Wing)
{
    const double Gap=FMath::Abs(Reach.Y-(Wing>0 ? 99 : -81));
    return FMath::Max(FMath::SmoothStep(7.,63.,Gap),
        FMath::SmoothStep(7.,46.,FMath::Abs(Reach.X-50.)));
}

double TimingError(double Error,double Charge)
{
    return FMath::SmoothStep(.066-.036*Charge,.19-.032*Charge,FMath::Abs(Error));
}
}

const TCHAR* Practice::WindowName() const
{
    if (!ApexFrame || !HitFrame) return TEXT("");
    return FromApex() < -ApexBand ? TEXT("Rise") : FromApex()>ApexBand ? TEXT("Drop") : TEXT("Apex");
}

double Practice::WindowScale() const
{
    const double Offset=FromApex();
    return 1.+(Offset<0 ? -.20 : .22)*FMath::SmoothStep(ApexBand,.30,FMath::Abs(Offset));
}

FVector Practice::Target() const
{
    const double Cross=FMath::SmoothStep(50.,290.,-Contact.Y*Aim.Y);
    const double Angle=Cross*FMath::SmoothStep(.45,.95,FMath::Abs(Aim.Y));
    const bool Lob=Return==Stroke::Lob;
    const double Tap=Return==Stroke::Topspin ? 1.-FMath::SmoothStep(.18,.63,Charge) : 0.;
    const double Wide=FMath::SmoothStep(.28,.92,FMath::Abs(Aim.Y));
    const double Depth=(Lob ? 902. : 932.)+Aim.X*(Lob ? 142. : 210.)-Angle*(Lob ? 45. : 162.);
    const double Width=(Lob ? 310. : 356.)+Angle*34.;
    return {FMath::Lerp(Depth,710.+Aim.X*156.-Wide*192.,Tap),
        Aim.Y*FMath::Lerp(Width,393.,Tap),0};
}

void Practice::Predict()
{
    Path.Reset(740);
    Path.Add(B.P);
    Ball Copy=B;
    FirstBounce=ApexFrame=0;
    while (Path.Num()<1200 && Copy.P.X>-BackFence+BallRadius && Copy.Bounces<2)
    {
        const Event E=Copy.Advance();
        if (E==Event::Net || E==Event::Fence) break;
        if (E==Event::Bounce && !FirstBounce) FirstBounce=Path.Num();
        if (FirstBounce && !ApexFrame && Copy.V.Z<=0)
            ApexFrame=Path.Num()-int(Path.Last().Z>Copy.P.Z);
        Path.Add(Copy.P);
    }
    if (FirstBounce && !ApexFrame) ApexFrame=Path.Num()+FMath::RoundToInt(FMath::Max(0.,Copy.V.Z)/(981*Step));
}

void Practice::Plan()
{
    double Best=1.e9;
    const Athletics& Body=Athletics::For(Settings);
    const int Previous=HitFrame;
    const int PreviousWing=Side;
    const double BrakeTime=Velocity.Size2D()/(Body.Brake*B.Court.Traction);
    const bool ChooseDepth=Assist && Path.IsValidIndex(ApexFrame) && ApexFrame>FirstBounce;
    const double StopX=Player.X+Velocity.X*.5*BrakeTime;
    const double Lead=FMath::Clamp((ApexFrame-Frame)*Step-.26,0.,.25);
    double Depth=FMath::Clamp(StopX+Velocity.X*Lead,-BackLimit,-655.)+50;
    if (ChooseDepth && Velocity.X< -55 && PreviousStick.X<.25)
    {
        const double BackSpeed=-Velocity.X+.16*FMath::Max(0.,Effort.X);
        const double Retreat=FMath::SmoothStep(100.,285.,BackSpeed)*FMath::SmoothStep(.38,1.1,(ApexFrame-Frame)*Step);
        const double High=FMath::SmoothStep(118.,156.,Path[ApexFrame].Z);
        const int Drop=FMath::Min(Path.Num()-2,ApexFrame+64);
        const double Later=FMath::Max(-BackLimit+50.,Path[Drop].X);
        Depth=FMath::Lerp(Depth,FMath::Min(Depth,Later),Retreat*High);
    }
    const bool Peak=ChooseDepth && FMath::Abs(Depth-Path[ApexFrame].X)<90 && Path[ApexFrame].Z<=169;
    for (int i=FMath::Max(FirstBounce+1,Frame+2);i<Path.Num()-1;++i)
    {
        const FVector P=Path[i];
        if (P.X < -BackLimit+50 || P.X > -605 || P.Z<29 || P.Z>178) continue;
        const double Left=(i-Frame)*Step;
        const FVector Projected=Player+Velocity*FMath::Min(.5*BrakeTime,Left);
        for (int Wing : {-1,1})
        {
            const FVector Goal(P.X-50,P.Y-(Wing>0 ? 99 : -81),0);
            const double Travel=FVector::Dist2D(Goal,Projected);
            const double Rush=FMath::Max(0.,Travel-Body.ReachSpeed*FMath::Max(0.,Left-Body.ReachDelay));
            const double Height=FMath::Abs(P.Z-102);
            const double HeightCost=ChooseDepth ? .23*Height+.95*FMath::Max(0.,Height-42)+2.6*FMath::Max(0.,65.-P.Z) :
                .58*Height+1.5*FMath::Max(0.,Height-32);
            const double Position=ChooseDepth ? .24*Travel+.54*FMath::Abs(P.X-Depth)
                +(Peak ? 40.*FMath::SmoothStep(0.,.12,FMath::Abs(i-ApexFrame)*Step) : 0.) : .45*Travel;
            const double Score=Position+3*Rush+HeightCost+2*FMath::Max(0.,FMath::Abs(Goal.Y)-550)
                +(Previous ? (ChooseDepth ? .08 : .5)*FMath::Abs(i-Previous)+(Wing==PreviousWing ? 0 : 34) : 0);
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

void Practice::Receive(const FeedShot& Shot)
{
    B=Ball::Launch({1120,Shot.From,Shot.Height},{-Shot.Depth,Shot.Width,0},Shot.Pace,Shot.Spin,Conditions::From(Settings));
    Frame=HitFrame=0;
    Predict();
    if (FirstBounce) Plan();
    State=Phase::Incoming;
    Feedback.Reset();
    MissReason.Reset();
    Pace=0;
    Holding=Committed=Released=false;
    Charge=0;
    Swing=1;
    Aim=FVector::ZeroVector;
    Return=Stroke::Topspin;
}

bool Practice::Press(Stroke Type,FVector Direction)
{
    if (State!=Phase::Incoming || Committed || HitFrame<=Frame || Swing<Duration+.45) return false;
    if (Holding)
    {
        if (ContactIn()<=.26 || Type==Return) return false;
        Return=Type;
        return true;
    }
    Holding=true;
    Released=false;
    Charge=0;
    Aim=FVector::ZeroVector;
    Return=Type;
    MissReason.Reset();
    CarryDistance=AssistDistance=0;
    const FVector Gap=Setup-Player;
    const FVector Heading=Gap.GetSafeNormal2D();
    Running=(Velocity|Heading)>65 || (Direction|Heading)>.32 || (PreviousStick|Heading)>.32;
    Approach=Assist && !Running ? Player+Gap.GetClampedToMaxSize(AdjustmentLimit) : Setup;
    if (Assist && Path.IsValidIndex(HitFrame) && OutsideStrikeZone(ProjectReach()))
    {
        // Keep the wing. Search the same bounce for a nearby ball the moving player can actually reach.
        Practice Later=*this;
        const int Original=HitFrame, Last=FMath::Min(Path.Num()-2,Original+28);
        double Best=BIG_NUMBER;
        for (int i=HitFrame+2;i<=Last;i+=2)
        {
            const FVector P=Path[i];
            if (P.Z<26 || P.Z>178 || P.X< -BackLimit+50) continue;
            Later.HitFrame=i;
            Later.Contact=P;
            Later.Setup=P-FVector(50,Side>0 ? 99 : -81,P.Z);
            Later.Approach=Running ? Later.Setup : Player+(Later.Setup-Player).GetClampedToMaxSize(AdjustmentLimit);
            const FVector Reach=Later.ProjectReach();
            if (OutsideStrikeZone(Reach)) continue;
            const double Cost=SpacingError(Reach,Side)*55+.55*FMath::Abs(P.Z-102)+.85*(i-Original);
            if (Cost>=Best) continue;
            Best=Cost;
            Contact=P;
            Setup=Later.Setup;
            Approach=Later.Approach;
            HitFrame=i;
        }
        ReleaseIn=ContactIn()-Windup;
    }
    return true;
}

void Practice::Release()
{
    if (!Holding) return;
    Holding=false;
    Swing=0;
    Grace=.22;
    Released=State==Phase::Incoming && HitFrame && FirstBounce;
    Error=-ReleaseIn;
    Committed=State==Phase::Incoming && Error>=-EarlyLimit && HitFrame>Frame;
    Duration=Committed ? FMath::Max(Step,ContactIn()) : FMath::Min(.30,FMath::Max(Windup,ContactIn()));
    if (!Committed)
    {
        MissReason=Error<0 ? TEXT("Early release") : TEXT("Late release");
        Contact=Player+FVector(50,Side>0 ? 99. : -81.,100);
    }
}

void Practice::Finish(const TCHAR* Message)
{
    Feedback=Message;
    State=Phase::Result;
    ResultTime=0;
    Holding=Committed=false;
}

SwingIntent SwingIntent::Plan(Stroke Type,double Power,double Error,double Balance,FVector Reach,int Wing)
{
    const double Low=FMath::SmoothStep(10.,63.,94.-Reach.Z);
    const double High=FMath::SmoothStep(7.,63.,Reach.Z-103.);
    const double Spacing=SpacingError(Reach,Wing);
    const double Rushed=TimingError(Error,Power);
    const double Load=FMath::Clamp(Power,0.,1.);
    const double Transfer=(.64+.36*Balance)*(1.-.32*Spacing-.18*Rushed)*(1.-.19*Low-.11*High);
    const double Up=.24*Low-.12*High;
    switch (Type)
    {
    case Stroke::Flat:  return {(1070.+1550.*Load)*Transfer,.065+.024*Low};
    case Stroke::Slice: return {(865.+740.*Load)*Transfer,-.44+.12*Low-.08*High};
    case Stroke::Lob:   return {(680.+625.*Load)*Transfer,.43+.09*Low-.055*High};
    default:            return {(980.+1230.*Load)*Transfer,.44+Up};
    }
}

bool Practice::OutsideStrikeZone(FVector Reach) const
{
    const double Width=Reach.Y*Side;
    return Width>159 || Width<5 || FMath::Abs(Reach.X-50)>52 || Reach.Z>180 || Reach.Z<24;
}

Event Practice::Strike()
{
    Committed=false;
    const FVector Reach=B.P-Player;
    if (B.Bounces!=1 || OutsideStrikeZone(Reach))
    {
        const bool Wide=FMath::Abs(Reach.Y)>159 || Reach.Y*Side<5;
        MissReason=Reach.Z>180 ? TEXT("Too high") : Reach.Z<24 ? TEXT("Too low") :
            Wide ? (Reach.Y>0 ? TEXT("Move right") : TEXT("Move left")) :
            Reach.X>50 ? TEXT("Move forward") : TEXT("Move back");
        Finish(TEXT("Move into position"));
        return Event::Miss;
    }
    Contact=B.P;
    SpeedAtHit=Velocity.Size2D();
    RunOut=FMath::SmoothStep(85.,210.,FMath::Abs(Velocity.Y))*FMath::Sign(Velocity.Y);
    ContactHeight=Reach.Z;
    const double Spacing=SpacingError(Reach,Side);
    const double Scale=WindowScale();
    const double Rushed=TimingError(Error/Scale,Charge);
    const double Difficulty=FMath::SmoothStep(23.,76.,FMath::Abs(Reach.Z-105));
    const double Unsteady=FMath::Clamp(1.-Balance,0.,1.);
    Quality=(1.-.62*Spacing)*(1.-.53*Rushed)*(1.-.77*Unsteady)*(1.-.41*Difficulty);
    Rescued=Spacing>.37 || FMath::Abs(Error)>.126 || Quality<.55;
    const bool Slice=Return==Stroke::Slice, Flat=Return==Stroke::Flat, Lob=Return==Stroke::Lob;
    const double Block=Assist && !Lob ? FMath::SmoothStep(.12,.15,Error) : 0.;
    const double Power=Charge*(1.-.36*Block);
    Delivery=SwingIntent::Plan(Return,Power,Error/Scale,Balance,Reach,Side);
    const double Rotation=FMath::Clamp(Delivery.Forward*Delivery.Lift*.29,-240.,340.)*(.78+.22*Quality);
    FVector To=Target();
    if (Assist)
    {
        const double Safety=FMath::Max(Block,Flat ? FMath::SmoothStep(.2,.66,Spacing) : 0.);
        To.Y*=1.-.15*Safety;
        To.X=FMath::Lerp(To.X,880.,.29*Safety);
    }
    const FVector Normal=(To-B.P).GetSafeNormal2D();
    const double Closing=FMath::Max(0.,-(B.V|Normal));
    const double RacketSpeed=Delivery.Forward+(Velocity|Normal)*.28;
    const double Rise=FMath::SmoothStep(ApexBand,.30,-FromApex());
    const double Drop=FMath::SmoothStep(ApexBand,.30,FromApex());
    const double Rebound=(.36+.12*Rise*Quality-.13*Drop)*Closing+1.36*RacketSpeed*(1.-.075*Drop);
    const double MinimumFlight=(Slice ? .87 : Flat ? .54 : .61)+.12*Difficulty;
    const double Distance=FVector::Dist2D(B.P,To);
    double Speed=FMath::Clamp(Rebound,Distance/1.28,Distance/MinimumFlight);
    if (Lob)
        Speed=FMath::Sqrt(981.*Distance)*(1.035+.205*Power*(.45+.55*Quality));
    else Speed*=Athletics::For(Settings).BallPace;
    const FVector Tangent=FVector::UpVector^Normal;
    const FVector IncomingSlip=FVector::VectorPlaneProject(B.V+(B.Spin^(-Normal*BallRadius)),Normal);
    const FVector IncomingSpin=B.Spin;
    const double Sidespin=Slice ? Side*(48.+47.*Power)*(.68+.32*Quality) : 0.;
    B=Ball::Launch(B.P,To,Speed,Rotation,B.Court,Sidespin);
    if (!Lob)
    {
        // Pick a playable nominal trajectory before applying the actual face and timing errors.
        for (int Try=0;Try<6;++Try)
        {
            Ball Probe=B;
            for (int i=0;i<150 && Probe.P.X<0;++i) Probe.Fly(1./120);
            if (Probe.P.Z>(Flat ? 109. : Slice ? 117. : 132.) || Speed<=1650) break;
            Speed*=.94;
            B=Ball::Launch(B.P,To,Speed,Rotation,B.Court,Sidespin);
        }
    }
    const double Risk=(1.+.16*Rise*Power-.18*Drop)*(.56+.65*Power)*(Flat ? 1.15 : Lob ? .78 : Slice ? .92 : .86);
    const double Pull=Side*FMath::Sign(Error)*Rushed;
    const double Jam=Reach.Y*Side<(Side>0 ? 99 : 81) ? 1. : -1.;
    const double Face=FMath::Sign(Error)*Rushed+.66*Jam*Spacing+.34*Unsteady-.26*Difficulty;
    B.V+=IncomingSlip*(.012+.034*(1.-Quality));
    B.V+=Tangent*(Speed*Risk*(.084*Pull+.042*Jam*Side*Spacing+.036*Side*Unsteady));
    B.V.Z+=Speed*Risk*.043*Face;
    B.Spin+=IncomingSpin*.035+FVector::UpVector*((Velocity|Tangent)*.055+Error*145);
    Pace=B.V.Size()*.036;
    Feedback=Spacing>.37 ? (Jam>0 ? TEXT("Jammed") : TEXT("Stretched")) :
        FMath::Abs(Error)>.126 ? TEXT("Rescued") :
        FMath::Abs(Error)>=GreenTime() ? (Error<0 ? TEXT("Early") : TEXT("Late")) :
        Quality>.89 && Charge>.91 && !Slice && !Lob ? TEXT("Crushed") :
        Unsteady>.26 ? TEXT("On the run") : TEXT("Clean");
    State=Phase::Outgoing;
    return Event::Hit;
}

Event Practice::Tick(FVector Stick)
{
    Time+=Step;
    Grace=FMath::Max(0.,Grace-Step);
    if (Holding)
    {
        Charge=FMath::Min(1.,Charge+Step/FullLoad);
        Aim=FMath::Lerp(Aim,Stick,Charge<.09 ? .36 : .075);
        if (HitFrame==Frame+1) Release();
    }
    PreviousStick=Stick;
    Move(Stick);
    Swing+=Step;
    if (State==Phase::Result)
    {
        ResultTime+=Step;
        return Event::None;
    }
    if (State==Phase::Outgoing) return Event::None;
    const Event E=B.Advance();
    ++Frame;
    if (E==Event::Net || E==Event::Fence) return E;
    if (B.Bounces>=2 || Frame>1200) return Event::Miss;
    if (!HitFrame || !FirstBounce) return E;
    const bool Retreat=Assist && !Released && Velocity.X< -100 && Frame<ApexFrame;
    if (!Holding && !Committed && Swing>.8 && Frame%12==0 && (ReleaseIn>.3 || Retreat)) Plan();
    ReleaseIn=ContactIn()-Windup;
    if (Committed && Frame>=HitFrame) return Strike();
    return E;
}
}
