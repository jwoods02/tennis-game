#include "Athlete.h"

namespace Tennis
{
FVector StrokePlan::Path(const AthleteBank& Bank,double Phase) const
{
    return Bank.Clips[Shot].Position(Phase*Rate)*PathScale;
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

StrokePlan FitStroke(const Practice& G,FVector Ball,int Wing,double Left,const Route& R)
{
    StrokePlan Best;
    const auto& Bank=*G.Settings.Athletes;
    const bool Cut=G.Return==Stroke::Slice;
    const double Load=FMath::SmoothStep(.22,.89,Left)*G.Balance*(G.Controlled ? .37 : 1.);
    const double Effort=Cut ? .34 : G.Controlled ? .12 : G.Return==Stroke::Flat ? .58+.40*Load :
        G.Return==Stroke::Lob ? .28+.26*Load : .30+.54*Load;
    const FVector Wanted=Spacing(Wing,Ball.Z,G.Return);
    const double Required=R.Distance/FMath::Max(.1,R.Time);
    const double Pressure=FMath::Max(FMath::SmoothStep(115.,385.,Required),FMath::SmoothStep(.32,.92,R.Demand));
    const double Incoming=FMath::Max(R.Speed-.63*R.Time*1200.,Required*(.42+.57*Pressure));
    const double Lead=FMath::Min(FMath::Lerp(.50,.285,Pressure),FMath::Max(.105,Left-.024));
    const double Pace=FMath::Clamp(.45*R.Speed+.8*Required,0.,G.RunCap);
    const double TargetSpeed=Cut ? 1280. : G.Return==Stroke::Lob ? 1170. : 1410.+1030.*Effort;
    for (int Index : Bank.Strokes[Wing>0])
    {
        const auto& C=Bank.Clips[Index];
        if ((C.Kind==MotionKind::Cut)!=Cut || C.Shaft.Y*Wing<.65) continue;
        const double Height=FMath::Abs(C.Strings.Z-Ball.Z);
        const double Rate=FMath::Clamp(1.+(Effort-C.Effort)*.16+FMath::Max(0.,.34-Left)*.65+.105*Pressure,.87,1.22);
        const double Distance=C.Position(-Lead*Rate).Size2D();
        const double Scale=FMath::Clamp((R.Distance+13.)/FMath::Max(15.,Distance),.61,1.04+Pressure*.16);
        const auto& Entry=C.At(-Lead*Rate);
        const FVector Direction=Entry.Joint(4)-Entry.Joint(3);
        const double Angle=FMath::Abs(FMath::UnwindRadians(G.Motion.Shoulders-FMath::Atan2(-Direction.X,Direction.Y)));
        const double Plant=(G.Motion.Support&Entry.Support()) ? 0. : 5.;
        const double Start=(C.Entry*Rate*Scale-R.Direction*Pace).Size2D();
        const double End=FMath::Max(0.,C.Exit.Y*Wing+10.);
        const FVector Carry=C.Carry*Rate*Scale;
        const double Follow=(Carry-Incoming*R.Direction).Size2D();
        const FVector Reach(C.Strings.X+BallRadius,C.Strings.Y,Ball.Z);
        const double Adjust=FVector::Dist2D(Reach,Wanted);
        const double Space=FMath::Max(0.,FVector::Dist2D(G.Player,Ball-Reach)-R.Distance);
        const double Speed=FMath::Abs(C.StrikeSpeed.X*Rate+Carry.X-TargetSpeed);
        const double Cost=Height+.87*FMath::Max(0.,Height-12.)+.35*Adjust+.35*Space+
            .087*Start+.056*End+(.115+.09*Pressure)*Follow+.008*Speed+C.QualityCost+
            FMath::Abs(C.Effort-Effort)*(17.+20.*FMath::SmoothStep(.32,.78,Left))+
            Angle*(Left>.6 ? 3. : 9.)+Plant+(C.Foot ? 0. : 7.);
        if (Best.Valid() && Best.Cost<=Cost) continue;
        Best.Shot=Index;
        Best.Cost=Cost;
        Best.Lead=Lead;
        Best.Rate=Rate;
        Best.PathScale=Scale;
        Best.Load=Load;
        Best.Pressure=Pressure;
        Best.Demand=R.Demand;
        Best.PredictedReach=Reach;
        Best.Exit=FMath::Clamp(C.Release/Rate,.17,.44);
    }
    if (!Best.Valid()) return Best;
    Best.Carry=Best.Pace(Bank,0.);
    Best.Form=R.Deficit>21 ? StrokeForm::Stretch : Left<.27 ? StrokeForm::Block :
        Pressure>.32 ? StrokeForm::Running : Load>.62 ? StrokeForm::Drive : StrokeForm::Rally;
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
    const double Adjustment=FMath::Lerp(3.4,11.5,Transfer);
    const FVector Follow=Pace+Gap*Adjustment;
    if (Time<=0) return Follow;
    const FVector Desired=(Gap-Pace*(.22*Time))/(.78*Time);
    const double Along=G.Velocity|Gap.GetSafeNormal2D();
    const double CatchUp=.56*FMath::Max(0.,Desired.Size2D()-Along);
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
                Take.Pressure=0.;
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
    ShotLead=FMath::Clamp(.226+.062*Plan.Load+.024*Plan.Pressure+(G.Return==Stroke::Flat ? .025 : 0.),.208,.333);
    G.ReleaseIn=G.ContactIn()-ShotLead;
}
}
