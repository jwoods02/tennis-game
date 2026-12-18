#include "Athlete.h"

namespace Tennis
{
FVector StrokePlan::Path(const AthleteBank& Bank,double Phase) const
{
    const FVector Root=Bank.Clips[Shot].Position(Phase*Rate)*PathScale;
    if (Stride==INDEX_NONE) return Root;
    const FVector Run=Bank.Clips[Stride].Position(Phase*StrideRate).RotateAngleAxis(StrideYaw,FVector::UpVector);
    return FMath::Lerp(Root,Run,TravelWeight);
}

FVector StrokePlan::Pace(const AthleteBank& Bank,double Phase) const
{
    return (Path(Bank,Phase+.012)-Path(Bank,Phase-.012))/.024;
}

namespace
{
FVector Spacing(int Wing,double Height,Stroke Type)
{
    const double Low=FMath::SmoothStep(0.,53.,84.-Height);
    const double High=FMath::SmoothStep(0.,69.,Height-108.);
    const double Forward=Type==Stroke::Slice ? 29. : 41.;
    const double Across=Wing>0 ? 97. : Type==Stroke::Slice ? 94. : 79.;
    return {Forward+Low*5.-High*7.,Wing*(Across-10.*High-6.*Low),Height};
}

bool InCourt(FVector P)
{
    return P.X>=-BackLimit+22 && P.X<=-547 && P.Z>=24 && P.Z<=176;
}

struct Route
{
    FVector Gap, Direction;
    double Time, Distance, Speed, Demand, Deficit;
    Route(const Practice& G,FVector Goal,double Left)
    {
        Gap=Goal-G.Player;
        Direction=Gap.GetSafeNormal2D();
        Distance=Gap.Size2D();
        Speed=G.Velocity|Direction;
        const double Cross=(G.Velocity-Speed*Direction).Size2D();
        const auto Profile=AthleteLimits::For(G.Settings.Get(Setting::Movement));
        const double Cap=G.RunCap*(1.-.34*FMath::Square(FMath::Min(0.,Direction.X)));
        const double Brake=Profile.Turn*G.B.Court.Traction;
        const double Push=Profile.Drive*.77*G.B.Court.Traction;
        const double Set=(G.TurnPlant.Active() ? FMath::Max(0.,-G.TurnPlant.Time) : 0.);
        const double Delay=FMath::Max(Set,FMath::Max(0.,-Speed)/Brake)+.4*Cross/Brake;
        const double Extra=.5*FMath::Square(FMath::Min(0.,Speed))/Brake;
        Time=FMath::Max(.02,Left-Delay);
        const double Initial=FMath::Max(0.,Speed);
        const double Rise=FMath::Clamp((Cap-Initial)/Push,0.,Time);
        const double Range=(Initial+.5*Push*Rise)*Rise+Cap*(Time-Rise);
        const double Overrun=FMath::Max(0.,Initial*Initial/(2*Brake)-Distance);
        Deficit=FMath::Max(0.,Distance+Extra-Range)+Overrun;
        Demand=(Distance+Extra+.75*Overrun)/FMath::Max(38.,Range);
    }
};

double BallCost(const Practice& G,FVector Contact,int Wing,int Frame,FVector Goal,const Route& R)
{
    const double Depth=G.Assist ? .01*G.Settings.Help.Depth : 0.;
    const double Preferred=G.Assist ? .01*G.Settings.Help.Forehand : 0.;
    const double Lead=FMath::Clamp((Frame-G.Frame)*Step-.25,0.,.32);
    const double Ready=FMath::Clamp(G.Player.X+G.Velocity.X*Lead-Depth*165.,-BackLimit,-605.);
    const double Rise=(G.ApexFrame-Frame)*Step;
    const double Height=FMath::Abs(Contact.Z-97.);
    const double Flight=.43*Height+1.36*FMath::Max(0.,Height-41.)+35*FMath::Max(0.,Rise-.15);
    const double Change=G.HitFrame && Wing!=G.Side ? 18. : 0.;
    const double Boundary=FMath::Max(0.,FMath::Abs(Goal.Y)-670)+FMath::Max(0.,-BackLimit-Goal.X);
    const double Forward=FMath::Max(0.,Goal.X-G.Player.X);
    const double Short=Forward*FMath::SmoothStep(-1090.,-755.,Contact.X);
    return Flight+2.8*R.Deficit+.20*R.Distance+.30*FMath::Abs(Goal.X-Ready)-.14*Short+
        19*FMath::SmoothStep(.64,1.06,R.Demand)+Change+4.*Boundary+(Wing<0 ? Preferred*49. : 0.);
}

void StrideFor(const Practice& G,StrokePlan& Plan,const Route& R)
{
    const auto& Bank=*G.Settings.Athletes;
    const auto& Arm=Bank.Clips[Plan.Shot];
    const double Required=FMath::Max(R.Distance/(R.Time+.06),R.Speed-.56*R.Time*1200.);
    const double Need=FMath::Max(Required,(R.Demand-.32)*530.);
    const double Weight=FMath::SmoothStep(121.,370.,Need);
    if (Weight<.05 || R.Distance<26) return;
    double Best=BIG_NUMBER;
    for (int Index : Bank.Strides)
    {
        const auto& Clip=Bank.Clips[Index];
        const FVector V=(Clip.Position(.16)-Clip.Position(-.24))/.40;
        const double Speed=V.Size2D();
        const double Turn=FMath::RadiansToDegrees(FMath::Atan2((V^R.Direction).Z,V|R.Direction));
        if (FMath::Abs(Turn)>62 || Speed<205) continue;
        const double Target=FMath::Clamp(Need+45.,280.,G.RunCap);
        const double Rate=FMath::Clamp(Target/Speed,.84,1.20);
        const double Contact=Clip.Velocity(0).Size2D()*Rate;
        const double Foot=(Clip.Foot&Arm.Foot) ? 0. : Clip.Foot ? 21. : 34.;
        const double TurnCost=.71*FMath::Abs(Turn)+.08*FMath::Abs(Clip.Entry.Size2D()*Rate-R.Speed);
        const double Cost=Foot+TurnCost+.22*FMath::Abs(Contact-Target)+.35*FMath::Abs(Speed*Rate-Target)+
            74.*FMath::Abs(Rate-1.)+.28*FMath::Abs(Clip.At(0).Joint(9).Z-Arm.At(0).Joint(9).Z);
        if (Cost>=Best) continue;
        Best=Cost;
        Plan.Stride=Index;
        Plan.StrideRate=Rate;
        Plan.StrideYaw=FMath::Clamp(Turn,-44.,44.);
        Plan.TravelWeight=Weight;
    }
}

StrokePlan FitStroke(const Practice& G,FVector Ball,int Wing,double Left,const Route& R)
{
    StrokePlan Best;
    const auto& Bank=*G.Settings.Athletes;
    const bool Cut=G.Return==Stroke::Slice;
    const double Load=FMath::SmoothStep(.22,.89,Left)*G.Balance*(G.Controlled ? .37 : 1.);
    const double Effort=Cut ? .34 : G.Controlled ? .12 : G.Return==Stroke::Flat ? .58+.40*Load :
        G.Return==Stroke::Lob ? .28+.26*Load : .30+.54*Load;
    const double Carry=FMath::Clamp(.4*R.Speed+.74*R.Distance/FMath::Max(.16,R.Time),0.,G.RunCap);
    const FVector Wanted=Spacing(Wing,Ball.Z,G.Return);
    const double Pace=FMath::Clamp(Carry,30.,255.);
    const double Turn=G.Motion.Shoulders;
    for (int Index : Bank.Arms[Wing>0])
    {
        const auto& C=Bank.Clips[Index];
        if ((C.Kind==MotionKind::Cut)!=Cut) continue;
        const FVector Reach=C.Palm+Racquet::PalmToCenter*C.Shaft+FVector(BallRadius,0,0);
        const double Height=FMath::Abs(Reach.Z-Ball.Z);
        const double Warp=FMath::Abs(Reach.X-Wanted.X)+FMath::Abs(Reach.Y-Wanted.Y);
        const double Rate=FMath::Clamp(1.+(Effort-C.Effort)*.15+FMath::Max(0.,.37-Left)*.54,.87,1.22);
        const double Lead=FMath::Min(.54/Rate,FMath::Max(.21,Left-.018));
        const double Scale=FMath::Clamp((R.Distance+12.)/FMath::Max(20.,C.Position(-.32).Size2D()),.34,1.14);
        const FVector Entry=C.Entry*Rate*Scale;
        const FVector Exit=C.Exit*Rate*Scale;
        const FVector Direction=C.At(-Lead*Rate).Joint(4)-C.At(-Lead*Rate).Joint(3);
        const double Angle=FMath::Abs(FMath::UnwindRadians(Turn-FMath::Atan2(-Direction.X,Direction.Y)));
        const double Plant=(G.Motion.Support&C.At(-Lead*Rate).Support()) ? 0. : 4.;
        const double Start=(Entry-R.Direction*Pace).Size2D();
        const double End=FMath::Max(0.,Exit.Y*Wing+10.);
        const double Cost=.78*Height+.42*Warp+.128*Start+.056*End+
            FMath::Abs(C.Effort-Effort)*(14.+18.*FMath::SmoothStep(.32,.78,Left))+
            Angle*(Left>.6 ? 3. : 9.)+Plant+(C.Foot ? 0. : 5.);
        if (Best.Valid() && Best.Cost<=Cost) continue;
        Best.Shot=Index;
        Best.Cost=Cost;
        Best.Lead=Lead;
        Best.Rate=Rate;
        Best.PathScale=Scale;
        Best.Load=Load;
        Best.Demand=R.Demand;
        Best.PredictedReach=FMath::Lerp(Wanted,Reach,.48);
        Best.PredictedReach.Z=Ball.Z;
        Best.Exit=FMath::Clamp(C.Release/Rate,.17,.41);
    }
    if (!Best.Valid()) return Best;
    StrideFor(G,Best,R);
    Best.Exit=FMath::Lerp(Best.Exit,.375,Best.TravelWeight);
    Best.Carry=Best.Pace(Bank,0.);
    Best.Form=R.Deficit>22 ? StrokeForm::Stretch : Best.TravelWeight>.29 ? StrokeForm::Running :
        Left<.29 ? StrokeForm::Block : Load>.62 ? StrokeForm::Drive : StrokeForm::Rally;
    return Best;
}
}

void TennisAthlete::FindWindow(Practice& G)
{
    if (!G.FirstBounce) return;
    int Selected=0, Wing=1;
    double Best=BIG_NUMBER;
    for (int I=FMath::Max(G.Frame+3,G.FirstBounce+1);I<G.Path.Num()-1;I+=2)
    {
        const FVector Ball=G.Path[I];
        if (!InCourt(Ball)) continue;
        const double Left=(I-G.Frame)*Step;
        for (int Side : {-1,1})
        {
            const FVector Goal=Ball-Spacing(Side,Ball.Z,G.Return);
            const Route R(G,Goal,Left);
            const double Score=BallCost(G,Ball,Side,I,Goal,R);
            if (Score>=Best) continue;
            Best=Score;
            Selected=I;
            Wing=Side;
        }
    }
    G.HitFrame=Selected;
    if (!Selected) { G.ReleaseIn=4.; Preview=INDEX_NONE; return; }
    G.Side=Wing;
    G.Contact=G.Path[Selected];
    G.Setup=G.Contact-Spacing(Wing,G.Contact.Z,G.Return);
    ShotLead=.282;
    G.ReleaseIn=G.ContactIn()-ShotLead;
    if (Preview!=INDEX_NONE && G.Settings.Athletes->Clips[Preview].Side!=Wing) Preview=INDEX_NONE;
    if (Preview==INDEX_NONE && G.Frame>=30 && G.ContactIn()<=.78 && G.ContactIn()>.18)
    {
        const Route R(G,G.Setup,G.ContactIn());
        Preview=FitStroke(G,G.Contact,Wing,G.ContactIn(),R).Shot;
    }
}

FVector TennisAthlete::ApproachVelocity(const Practice& G,double Remaining) const
{
    const auto& Bank=*G.Settings.Athletes;
    const double Time=FMath::Max(0.,Remaining-Plan.Lead);
    const double Phase=-FMath::Min(Remaining,Plan.Lead);
    const FVector Position=Plan.Target+Plan.Path(Bank,Phase);
    const FVector Pace=Plan.Pace(Bank,Phase);
    const FVector Gap=Position-G.Player;
    const auto& Stroke=Bank.Clips[Plan.Shot];
    const double WeightShift=FMath::Clamp(-Stroke.Plant/Plan.Rate,.092,.215);
    const double Transfer=FMath::SmoothStep(.046,WeightShift+.05,Remaining);
    const double Adjustment=FMath::Lerp(1.1,7.8,Transfer);
    const FVector Follow=Pace+Gap*Adjustment;
    if (Time<=0) return Follow;
    const FVector Desired=(Gap-Pace*(.28*Time))/(.72*Time);
    const double Along=G.Velocity|Gap.GetSafeNormal2D();
    const double CatchUp=.38*FMath::Max(0.,Desired.Size2D()-Along);
    return FMath::Lerp(Follow,Desired+Gap.GetSafeNormal2D()*CatchUp,FMath::SmoothStep(0.,.22,Time));
}

void TennisAthlete::Intercept(Practice& G,FVector Stick)
{
    const int Initial=G.HitFrame;
    const int First=FMath::Max3(G.FirstBounce+1,G.Frame+2,Initial-42);
    const int Last=FMath::Min(G.Path.Num()-2,Initial+54);
    double Best=BIG_NUMBER;
    StrokePlan Selected;
    int ContactFrame=0, Side=0;
    bool Running=false;
    for (int Wing : {-1,1})
    {
        for (int Offset : {0,-5,5,-13,13,-23,23,-36,36,50})
        {
            if (G.Controlled && (Offset!=0 || Wing!=G.Side)) continue;
            const int I=Initial+Offset;
            if (I<First || I>Last) continue;
            const FVector Ball=G.Path[I];
            if (!InCourt(Ball)) continue;
            const double Left=(I-G.Frame)*Step;
            const bool Read=Preview!=INDEX_NONE && G.Settings.Athletes->Clips[Preview].Side==Wing;
            if (Left<(Read ? .092 : .118)) continue;
            const FVector Goal=Ball-Spacing(Wing,Ball.Z,G.Return);
            const Route R(G,Goal,Left);
            const double Base=BallCost(G,Ball,Wing,I,Goal,R)+.21*FMath::Abs(Offset);
            if (Base>Best) continue;
            auto Take=FitStroke(G,Ball,Wing,Left,R);
            if (!Take.Valid()) continue;
            const bool Towards=G.Controlled ? G.Running :
                (Stick|R.Direction)>.31 || (G.PreviousStick|R.Direction)>.31 || R.Speed>76;
            const double Budget=G.Assist && !Towards ? G.Help().Steps : BIG_NUMBER;
            const FVector Stance=Ball-Take.PredictedReach;
            Take.Target=G.LoadPosition+(Stance-G.LoadPosition).GetClampedToMaxSize(Budget);
            if (!Towards && G.Assist)
            {
                const double Range=FVector::Dist2D(Take.Target,G.LoadPosition);
                const double Allowance=FMath::Min(Budget,Range+12.);
                const double Displacement=G.Settings.Athletes->Clips[Take.Shot].Position(-Take.Lead*Take.Rate).Size2D();
                Take.PathScale=FMath::Min(Take.PathScale,Allowance/FMath::Max(1.,Displacement));
                Take.TravelWeight=0.;
                Take.Carry=Take.Pace(*G.Settings.Athletes,0.);
            }
            const double Error=FVector::Dist2D(Take.Target,Stance);
            const double Estimate=Base+.64*Take.Cost+2.3*Error;
            if (Estimate>Best+18.) continue;
            Practice Probe=G;
            Probe.HitFrame=I;
            Probe.Motion.Plan=Take;
            Probe.Contact=Ball;
            Probe.Side=Wing;
            Probe.Running=Towards;
            while (Probe.Frame<I)
            {
                Probe.Move({});
                ++Probe.Frame;
            }
            const FVector Reach=Ball-Probe.Player;
            const double Gap=FVector::Dist2D(Reach,Take.PredictedReach);
            const double Score=Estimate+1.21*Gap+(ReachIssue(Probe,Reach) ? 280. : 0.)+
                .055*FVector::Dist2D(Probe.Velocity,Take.Carry);
            if (Score>=Best) continue;
            Best=Score;
            Selected=Take;
            if (Wing*Reach.Y<48) Selected.Form=StrokeForm::Crowded;
            else if (Wing*Reach.Y>(Wing>0 ? 119 : 104) || Gap>29) Selected.Form=StrokeForm::Stretch;
            ContactFrame=I;
            Side=Wing;
            Running=Towards;
        }
    }
    Plan=Selected;
    if (!Plan.Valid()) return;
    G.Side=Side;
    G.HitFrame=ContactFrame;
    G.Contact=G.Path[ContactFrame];
    G.Setup=G.Contact-Plan.PredictedReach;
    G.Approach=Plan.Target;
    G.Running=Running;
    ShotLead=FMath::Clamp(.226+.062*Plan.Load+.024*Plan.TravelWeight+(G.Return==Stroke::Flat ? .025 : 0.),.208,.333);
    G.ReleaseIn=G.ContactIn()-ShotLead;
}
}
