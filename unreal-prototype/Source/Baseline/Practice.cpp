#include "Practice.h"

namespace Tennis
{
double SwingIntent::SpacingError(FVector Reach,int Wing)
{
    const double Gap=FMath::Abs(Reach.Y-(Wing>0 ? 99 : -81));
    return FMath::Max(FMath::SmoothStep(7.,63.,Gap),
        FMath::SmoothStep(7.,46.,FMath::Abs(Reach.X-50.)));
}

static double TimingError(double Error,double Charge)
{
    return FMath::SmoothStep(.066-.036*Charge,.19-.032*Charge,FMath::Abs(Error));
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

double Practice::BlockWeight() const
{
    if (!Assist || Controlled || (Return!=Stroke::Topspin && Return!=Stroke::Flat)) return 0.;
    const double IncomingSpeed=HitFrame>0 && Path.IsValidIndex(HitFrame) ?
        FVector::Dist2D(Path[HitFrame-1],Path[HitFrame])/Step : B.V.Size2D();
    return FMath::SmoothStep(1080.,1400.,IncomingSpeed)*(1.-FMath::SmoothStep(.30,.48,Charge));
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
    const double Margin=Assist ? Help().Margin : 0.;
    FVector To{FMath::Lerp(Depth,710.+Aim.X*156.-Wide*192.,Tap)-Margin*FMath::Max(0.,Aim.X),
        Aim.Y*(FMath::Lerp(Width,393.,Tap)-Margin),0};
    const double Block=BlockWeight();
    if (Block>0)
    {
        const double Redirect=(1.-FMath::SmoothStep(.20,1.,FMath::Abs(Error)/GreenTime()))*
            Balance*(1.-SwingIntent::SpacingError(Contact-Player,Side));
        To.X=FMath::Lerp(To.X,1010.+Aim.X*85.-Margin-Angle*90.*Redirect,Block);
        To.Y*=1.-.9*Block*(1.-Redirect);
    }
    return To;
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
    if (ChooseDepth) Depth-=Settings.Help.Depth*1.6;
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
            const double Score=Position+(Assist && Wing<0 ? Settings.Help.Forehand*.5 : 0.)+3*Rush+HeightCost+2*FMath::Max(0.,FMath::Abs(Goal.Y)-550)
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
    Holding=Committed=Released=Controlled=false;
    Racket={};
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
        if (ContactIn()<=(Assist ? .001*Settings.Help.Commitment : .26) || Type==Return) return false;
        Return=Type;
        if (Assist && !Running) Approach=LoadPosition+(Setup-LoadPosition).GetClampedToMaxSize(Help().Steps);
        return true;
    }
    Holding=true;
    Released=false;
    Controlled=false;
    Racket={};
    LoadPosition=Player;
    Charge=Assist ? FMath::Min(Frame*Step,Settings.Help.Preparation*.001)/FullLoad : 0.;
    Aim=FVector::ZeroVector;
    Return=Type;
    MissReason.Reset();
    CarryDistance=AssistDistance=0;
    const FVector Gap=Setup-Player;
    const FVector Heading=Gap.GetSafeNormal2D();
    Running=(Velocity|Heading)>65 || (Direction|Heading)>.32 || (PreviousStick|Heading)>.32;
    Approach=Assist && !Running ? Player+Gap.GetClampedToMaxSize(Help().Steps) : Setup;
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
            Later.Approach=Running ? Later.Setup : Player+(Later.Setup-Player).GetClampedToMaxSize(Help().Steps);
            const FVector Reach=Later.ProjectReach();
            if (OutsideStrikeZone(Reach)) continue;
            const double Cost=SwingIntent::SpacingError(Reach,Side)*55+.55*FMath::Abs(P.Z-102)+.85*(i-Original);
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
    Error=Controlled ? 0. : -ReleaseIn;
    Committed=State==Phase::Incoming && Error>=-EarlyLimit && HitFrame>Frame;
    Duration=Committed ? FMath::Max(Step,ContactIn()) : FMath::Min(.30,FMath::Max(Windup,ContactIn()));
    Racket={};
    if (Committed) ForecastRacket();
    else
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

const TCHAR* Practice::ReachIssue(FVector Reach) const
{
    const double Width=Reach.Y*Side;
    const double Stretch=Assist ? .01*Help().Reach : .8;
    if (Reach.Z>168+15*Stretch) return TEXT("Too high");
    if (Reach.Z<36-15*Stretch) return TEXT("Too low");
    if (Width>139+25*Stretch) return Side>0 ? TEXT("Move right") : TEXT("Move left");
    if (Width<17-15*Stretch) return Side>0 ? TEXT("Move left") : TEXT("Move right");
    if (FMath::Abs(Reach.X-50)>40+15*Stretch) return Reach.X>50 ? TEXT("Move forward") : TEXT("Move back");
    return nullptr;
}

Event Practice::Strike()
{
    Committed=false;
    const FVector Reach=B.P-Player;
    if (const TCHAR* Reason=B.Bounces==1 ? ReachIssue(Reach) : TEXT("Missed bounce"))
    {
        MissReason=Reason;
        Finish(TEXT("Move into position"));
        return Event::Miss;
    }
    Contact=B.P;
    SpeedAtHit=Velocity.Size2D();
    RunOut=FMath::SmoothStep(85.,210.,FMath::Abs(Velocity.Y))*FMath::Sign(Velocity.Y);
    ContactHeight=Reach.Z;
    if (Racket.Normal.IsNearlyZero()) PlanRacket();
    if (!Racket.Apply(B))
    {
        MissReason=TEXT("Missed the strings");
        Finish(TEXT("Off the frame"));
        return Event::Miss;
    }
    Pace=B.V.Size()*.036;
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
        const double Filter=Assist ? FMath::Pow(10.,(50-Settings.Help.Aim)*.014) : 1.;
        Aim=FMath::Lerp(Aim,Stick,FMath::Min(1.,(Charge<.09 ? .36 : .075)*Filter));
        if (Assist && Settings.Help.Automatic && HitFrame-Frame<=19 && HitFrame>Frame+1 && Racket.Normal.IsNearlyZero())
        {
            Practice Preview=*this;
            Preview.Controlled=true;
            Preview.Release();
            Racket=Preview.Racket;
        }
        if (HitFrame==Frame+1)
        {
            if (Assist && !Settings.Help.Automatic)
            {
                Holding=false;
                MissReason=TEXT("Release to swing");
            }
            else
            {
                Controlled=Assist;
                Release();
            }
        }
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
