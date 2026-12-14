#include "RecordedRally.h"
#include "AthleteSurface.h"
#include "ContinuousCapture.h"
#include "PlayerKinematics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"

namespace Tennis
{
FVector RecordedRally::Frame::Joint(int Index) const
{
    const auto& V = Markers[Index];
    return FVector(V[0], V[1], V[2])*.1;
}

FQuat RecordedRally::Frame::Racket() const
{
    return FRotationMatrix::MakeFromXY(FVector(Shaft[0], Shaft[1], Shaft[2]),
        FVector(Face[0], Face[1], Face[2])).ToQuat();
}

bool RecordedRally::Load()
{
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectContentDir()/TEXT("Player/Rally.opt"))) || Bytes.Num()<20)
        return false;
    FMemoryReader Reader(Bytes);
    int32 Magic, Hz, Count, Takes;
    Reader << Magic << Hz << Count << Takes << ShoePitch;
    static_assert(sizeof(Frame)==(Points*3+8)*sizeof(int16));
    if (Magic!=0x32594c52 || Hz!=Rate || Count!=Points || Takes<1 || !FMath::IsFinite(ShoePitch)) return false;

    int32 Forehands = 0, Drives = 0, Slices = 0;
    for (int32 Take=0; Take<Takes; ++Take)
    {
        if (Reader.TotalSize()-Reader.Tell()<8) return false;
        int32 Length, Hits;
        Reader << Length << Hits;
        if (Length<Rate || Hits<1 || int64(Length)*int64(sizeof(Frame))+int64(Hits)*8>Reader.TotalSize()-Reader.Tell())
            return false;
        const int32 Start = Frames.AddUninitialized(Length);
        Reader.Serialize(Frames.GetData()+Start, Length*sizeof(Frame));
        int32 Last = -1;
        for (int32 Hit=0; Hit<Hits; ++Hit)
        {
            int32 Index, Side;
            Reader << Index << Side;
            if (Index<Rate*3/4 || Index>Length-Rate*3/4 || Index<=Last || (Side!=1 && Side!=-1)) return false;
            const int32 Center = Start+Index;
            const Frame& At = Frames[Center];
            FVector Local[Points];
            for (int I=0; I<Points; ++I) Local[I] = At.Joint(I);
            const HumanPose Strike = PoseFromJoints(Local, ShoePitch);
            const FVector Palm = Strike.Wrist[1]+Strike.HandDirection[1]*8.5;
            if (Palm.Y*Side>0 && At.Racket().GetAxisX().Y*Side>.6)
            {
                const FVector Support = Strike.Wrist[0]+Strike.HandDirection[0]*8.5;
                const bool TwoHands = Side<0 && FVector::Dist(Palm,Support)<40;
                Swings.Add({Center, Side, Palm, TwoHands});
                if (Side>0) ++Forehands;
                else if (TwoHands) ++Drives;
                else ++Slices;
            }

            // A long gap can contain an undetected swing. Never run through one.
            if (Last>=0 && Index-Last<3*Rate)
            {
                const int32 End = Center-Rate*7/10;
                for (int32 I=Start+Last+Rate*3/5; I+Rate/4<=End; I+=5)
                    Steps.Add({I, End});
            }
            Last = Index;
        }
    }
    UE_LOG(LogTemp, Display, TEXT("Recorded rally: %d swings, %d steps. Motion adapted from Emmerson, Needham, Williams and Colyer (2026), https://doi.org/10.6084/m9.figshare.32085123.v1 CC BY 4.0 https://creativecommons.org/licenses/by/4.0/"), Swings.Num(), Steps.Num());
    UE_LOG(LogTemp, Display, TEXT("The used tennis motion capture dataset was obtained from https://tennisdb.cs.pollub.pl at the Lublin University of Technology."));
    return !Reader.IsError() && Reader.AtEnd() && Forehands && Drives && Slices && !Steps.IsEmpty();
}

double RecordedRally::Distance(const Frame& Sample, const FQuat& Turn) const
{
    double Cost = 0;
    for (int I : {3,4,13,14,19,20})
        Cost += FVector::DistSquared(Joints[I], Turn.RotateVector(Sample.Joint(I)))/400.;
    return Cost;
}

RecordedRally::Passage RecordedRally::Run(FVector Velocity, bool Braking) const
{
    const double Speed = Velocity.Size2D();
    if (Speed<45) return {};
    Passage Choice;
    double Best = BIG_NUMBER;
    auto Consider = [&](int32 Start, int32 End, bool Continue)
    {
        const FVector Pace = (Frames[Start+20].Velocity()+Frames[Start+40].Velocity())*.5;
        const double Angle = FMath::Clamp(FMath::Atan2((Pace^Velocity).Z, Pace|Velocity), -1., 1.);
        const FQuat Turn = Continue ? Active.Last().Turn : FQuat(FVector::UpVector, Angle);
        const double Scale = FMath::Clamp(Speed/FMath::Max(1.,Pace.Size2D()), .65, 1.35);
        const double Error = FVector::DistSquared(Velocity, Turn.RotateVector(Pace)*Scale);
        const Frame& Arrival = Frames[Start+40];
        const FVector Shoulders = Turn.RotateVector(Arrival.Joint(4)-Arrival.Joint(3));
        const FVector StanceWidth = Turn.RotateVector(Arrival.Joint(14)-Arrival.Joint(13));
        const double SquareUp = Braking ? (1.-FMath::SmoothStep(130.,320.,Speed)) : 0.;
        const double Cost = Error/3600.+FMath::Square((Scale-1.)*6)+Angle*Angle*3
            + SquareUp*(FMath::Square(Shoulders.X/10.)+FMath::Square((StanceWidth.Y-58.)/20.))
            + (Continue ? 0. : 4.+Distance(Frames[Start], Turn));
        if (Cost>=Best) return;
        Best = Cost;
        Choice = Continue ? Active.Last() : Passage{};
        Choice.Cursor = Continue ? Active.Last().Cursor : Start;
        Choice.End = End;
        Choice.Speed = Scale;
        Choice.Turn = Turn;
    };
    const Passage& Now = Active.Last();
    if (Now.Shot==INDEX_NONE && Now.Cursor+40<Now.End)
        Consider(int32(Now.Cursor), Now.End, true);
    for (const auto& Clip : Steps) Consider(Clip.Start, Clip.End, false);
    return Choice;
}

RecordedRally::Passage RecordedRally::Prepare(const Practice& Game, double PhaseTime) const
{
    // Once loaded, the aim stick cannot steer the run. Predict the plant with the game's own movement.
    Practice Plant = Game;
    if (Game.Holding || Game.Committed)
    {
        while (Plant.Frame<Plant.HitFrame)
        {
            Plant.Move({});
            ++Plant.Frame;
            Plant.Swing+=Step;
        }
    }
    const FVector Reach = Game.Contact-Plant.Player;
    const bool Connect = (Game.Holding || Game.Committed || Game.State==Phase::Outgoing) && !Game.OutsideStrikeZone(Reach);
    const FVector Goal = Connect ? Reach : FVector(50,Game.Side>0 ? 99. : -81.,100);
    const FVector Normal = ((Game.Target()-Game.Contact).GetSafeNormal2D()-Game.B.V.GetSafeNormal2D()*.4).GetSafeNormal2D();
    Passage Choice;
    double Best = BIG_NUMBER;
    for (int32 I=0; I<Swings.Num(); ++I)
    {
        const Swing& Shot = Swings[I];
        if (Shot.Side!=Game.Side || Shot.TwoHands!=(Game.Side<0 && Game.Return!=Stroke::Slice)) continue;
        const int32 Start = Shot.Center+FMath::RoundToInt(PhaseTime*Rate);
        const Frame& At = Frames[Shot.Center];
        const FQuat Source = At.Racket();
        const double Rise = FMath::Clamp((Goal.Z-Shot.Palm.Z)/Racquet::PalmToCenter,-1.,1.);
        const FVector Axis = (FVector::UpVector^Normal)*(Shot.Side*FMath::Sqrt(1.-Rise*Rise))+FVector::UpVector*Rise;
        const FVector Shift = Goal-Shot.Palm-Axis*Racquet::PalmToCenter;
        const double Cost = Shift.SizeSquared2D()/225. + FMath::Square(Shift.Z/4.)
            + FVector::DistSquared(Axis,Source.GetAxisX())*12.
            + FVector::DistSquared(Frames[Start].Velocity(), Game.Velocity)/22500.
            + FVector::DistSquared(At.Velocity(), Plant.Velocity)/14400.
            + Distance(Frames[Start], FQuat::Identity)*.15;
        if (Cost>=Best) continue;
        Best = Cost;
        Choice.Shot = I;
        Choice.End = Shot.Center+Rate*7/10;
        Choice.Blend = FMath::Clamp(-PhaseTime,Step,.19);
        Choice.Fit = FRotationMatrix::MakeFromXY(Axis, Normal).ToQuat()*Source.Inverse();
        if (Connect) Choice.Shift = FVector(Shift.X, Shift.Y, 0);
    }
    return Choice;
}

void RecordedRally::Advance(const Practice& Game, const Practice& Opponent)
{
    if (Feed!=Game.FeedNumber)
    {
        Active.Reset();
        Active.AddDefaulted();
        SearchIn = TurnIn = 0;
        SplitTime = PlantAge = 1;
        Feed = Game.FeedNumber;
    }
    Clock += Step;
    SplitTime += Step;
    PlantAge += Step;
    const double Speed = Game.Velocity.Size2D();
    const bool Incoming = Game.State==Phase::Incoming;
    const bool Reading = Game.State==Phase::Outgoing && (Opponent.Holding || Opponent.Committed)
        && Opponent.ContactIn()>0 && Opponent.ContactIn()<=.18;
    if (SplitTime>.55 && Speed<180 && (Reading || (Incoming && Game.Frame==1)))
        SplitTime = Reading ? -Opponent.ContactIn() : -.16;

    const double Brake = Athletics::For(Game.Settings).Brake*Game.B.Court.Traction;
    const bool Braking = (Game.Velocity|Game.Effort)<-Speed*Brake*.45;
    const bool Setting = Braking && Speed<Brake*.18 && Speed<165;
    if (Setting && PlantAge>.45 && FMath::Abs(Game.Velocity.Y)>55)
    {
        PlantAge = 0;
        PlantSide = FMath::Sign(Game.Velocity.Y);
        PlantAt = Game.Player+Game.Velocity*(Speed/(2*Brake));
    }
    const double Turn = Incoming && Game.HitFrame && (!Game.Released || Game.Committed) ?
        Game.Side*FMath::SmoothStep(0.,.46,.78-Game.ContactIn()) : 0.;
    TurnIn += (Turn-TurnIn)*Step*10;

    for (auto& Clip : Active)
    {
        Clip.Age += Step;
        Clip.Cursor = FMath::Min(Clip.Cursor+Clip.Speed*Step*Rate, double(Clip.End));
    }
    SearchIn -= Step;
    const double SinceHit = Game.Swing-Game.Duration;
    const double Finish = .43+.08*FMath::SmoothStep(1300.,2100.,Game.Delivery.Forward);
    const bool Swinging = SinceHit<Finish;
    const bool Loading = Game.Holding && Game.HitFrame && Game.ContactIn()<=.68;
    if (Loading || Swinging)
    {
        const int32 Current = Active.Last().Shot;
        const bool ReleasedMiss = Game.Swing<=Step && !Game.Committed && Game.State!=Phase::Outgoing;
        const bool TwoHands = Game.Side<0 && Game.Return!=Stroke::Slice;
        const bool ChangeGrip = Loading && Current!=INDEX_NONE && Swings[Current].TwoHands!=TwoHands;
        const double PhaseTime = Loading ? -FMath::Max(Step,Game.ContactIn()) : SinceHit;
        if (Current==INDEX_NONE || ChangeGrip || (ReleasedMiss && Game.Error<0))
            Active.Add(Prepare(Game,PhaseTime));
        else if (ReleasedMiss)
            Active.Last().LateMiss = true;
        Passage& Clip = Active.Last();
        if (Game.Committed) Clip.Blend = FMath::Min(Clip.Blend, Clip.Age-SinceHit);
        if (Game.State==Phase::Outgoing) Clip.Age = FMath::Max(Clip.Age,Clip.Blend);
        Clip.Cursor = Swings[Clip.Shot].Center+(Clip.LateMiss ? Game.Swing : PhaseTime)*Rate;
        Clip.Speed = Swinging ? 1. : 0.;
        SearchIn = 0;
    }
    else if (SearchIn<=0 || (Setting && !Active.Last().Ready()))
    {
        const FVector Ahead = Game.Velocity+Game.Effort.GetClampedToMaxSize(850.)*.07;
        Passage Next = Setting || (Ahead|Game.Velocity)<=0 ? Passage{} : Run(Ahead,Braking);
        if (Next.Age>0) Active.Last() = Next;
        else if (!Next.Ready() || !Active.Last().Ready()) Active.Add(Next);
        SearchIn = Next.Ready() ? .03 : .13;
    }
    while (Active.Num()>1 && Active[1].Age>=Active[1].Blend) Active.RemoveAt(0,1,EAllowShrinking::No);
    Sample(Game);
}

FQuat RecordedRally::Stance(const Practice& Game, FVector* Out) const
{
    using V = FVector;
    auto Pulse = [](double A, double Peak, double B, double T)
    {
        return FMath::SmoothStep(A,Peak,T)*(1.-FMath::SmoothStep(Peak,B,T));
    };
    const double Dip = Pulse(-.18,-.115,-.04,SplitTime);
    const double Lift = FMath::Max(0.,1.-FMath::Square((SplitTime-.035)/.08));
    const double Land = Pulse(.08,.185,.39,SplitTime);
    const double Set = Pulse(0.,.14,.35,PlantAge);
    const double Sway = FMath::Sin(Clock*4.7);
    const double Sink = 3*Dip+6*Land+3*Set;
    const V Hip(-3, Sway*2.6+TurnIn*3.5, 83.5+1.1*FMath::Sin(Clock*6.)+6*Lift-Sink);
    const FQuat Turn(V::UpVector, -.11+TurnIn*.38+.075*Sway);
    const V Chest = Hip+Turn.RotateVector(V(13+Sink*.55,0,46));
    const V Head = Chest+V(8,0,21);
    Out[0] = Head+V(9,0,-1);
    for (int I=0; I<2; ++I)
    {
        const double Side = I ? 1. : -1.;
        Out[1+I] = Head+V(0,Side*7,0);
        Out[3+I] = Chest+Turn.RotateVector(V(0,Side*20,0));
        Out[5+I] = Chest+Turn.RotateVector(V(9,Side*24,-28));
        Out[7+I] = Chest+Turn.RotateVector(V(32,Side*9,-22-Side*4+.9*Sway));
        Out[19+I] = Out[7+I]+Turn.RotateVector(V(7,-Side*4,3));
        Out[9+I] = Hip+V(0,Side*10,0);
        V Ankle(-Side*3,Side*(31+3*Lift),13.4657+3.14*Lift);
        if (Side==PlantSide && PlantAge<.32)
            Ankle += (PlantAt-Game.Player).GetClampedToMaxSize(10.)*(1.-FMath::SmoothStep(.15,.32,PlantAge));
        Out[13+I] = Ankle;
        Out[11+I] = BendPoint(Out[9+I],Ankle,Hip+V(48,Side*42,-31),42.572,40.197).Key;
        const V Sole = FRotator(ShoePitch,Side*14,0).Vector();
        Out[17+I] = Ankle-Sole*5;
        Out[15+I] = Ankle+Sole*17;
    }
    return Turn*FRotationMatrix::MakeFromXY(V(.65,-.55,.72+.045*Sway),V(-.3,1,.27)).ToQuat();
}

void RecordedRally::Sample(const Practice& Game)
{
    FQuat Racket = FQuat::Identity;
    Grip.SupportGrip = 0;
    for (auto& Clip : Active)
    {
        FVector Target[Points];
        FQuat Hold;
        double Support = 0;
        if (Clip.Ready()) Hold = Stance(Game,Target);
        else
        {
            const int32 Index = FMath::FloorToInt(Clip.Cursor);
            const Frame& A = Frames[Index];
            const Frame& B = Frames[FMath::Min(Index+1, Clip.End)];
            const double T = Clip.Cursor-Index;
            Hold = Clip.Turn*FQuat::Slerp(A.Racket(),B.Racket(),T);
            FVector Shift{};
            if (Clip.Shot!=INDEX_NONE)
            {
                const Swing& Shot = Swings[Clip.Shot];
                const double Time = (Clip.Cursor-Shot.Center)/Rate;
                const double Fit = 1.-FMath::SmoothStep(0.,1./6,FMath::Abs(Time));
                Hold = FQuat::Slerp(FQuat::Identity,Clip.Fit,Fit)*Hold;
                Shift = Clip.Shift*(1.-FMath::SmoothStep(0.,.48,FMath::Abs(Time)));
                if (Shot.TwoHands)
                    Support = FMath::SmoothStep(-.44,-.24,Time)*(1.-FMath::SmoothStep(.08,.23,Time));
            }
            for (int I=0; I<Points; ++I)
                Target[I] = Clip.Turn.RotateVector(FMath::Lerp(A.Joint(I),B.Joint(I),T))+Shift;
        }
        const double Weight = &Clip==&Active[0] ? 1. : FMath::SmoothStep(0.,Clip.Blend,Clip.Age);
        // Either face normal draws the same strings. Pick one roll for the whole transition.
        const FQuat Flipped = Hold*FQuat(1.,0.,0.,0.);
        if (Clip.Age==0) Clip.FlipFace = FMath::Abs(Racket|Flipped)>FMath::Abs(Racket|Hold);
        Racket = FQuat::Slerp(Racket,Clip.FlipFace ? Flipped : Hold,Weight);
        Grip.SupportGrip = FMath::Lerp(Grip.SupportGrip,Support,Weight);
        for (int I=0; I<Points; ++I) Joints[I] = FMath::Lerp(Joints[I],Target[I],Weight);
    }
    FVector World[Points];
    for (int I=0; I<Points; ++I) World[I] = Joints[I]+Game.Player;
    Body = PoseFromJoints(World,ShoePitch);
    Grip.Axis = Racket.GetAxisX();
    Grip.Face = Racket.GetAxisY();
    HoldRecordedRacket(Body,Grip);
}

void RecordedRally::Draw(UProceduralMeshComponent& Athlete) const
{
    static thread_local Surface Skin;
    Skin.BeginFrame(!Athlete.GetNumSections());
    DrawSkin(Skin,Body,false);
    DrawRacket(Skin,Grip);
    Skin.Apply(Athlete);
}
}
