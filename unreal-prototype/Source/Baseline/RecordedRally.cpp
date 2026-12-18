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

bool RecordedRally::Library::Load()
{
    if (!LoadPack(false) || !LoadPack(true)) return false;
    UE_LOG(LogTemp, Display, TEXT("Recorded rally: %d swings, %d steps. Motion adapted from Emmerson, Needham, Williams and Colyer (2026), https://doi.org/10.6084/m9.figshare.32085123.v1 CC BY 4.0 https://creativecommons.org/licenses/by/4.0/"), Swings.Num(), Steps.Num());
    UE_LOG(LogTemp, Display, TEXT("The used tennis motion capture dataset was obtained from https://tennisdb.cs.pollub.pl at the Lublin University of Technology."));
    return true;
}

bool RecordedRally::Library::LoadPack(bool Slice)
{
    TArray<uint8> Bytes;
    const TCHAR* File = Slice ? TEXT("Player/Slices.opt") : TEXT("Player/Rally.opt");
    if (!FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectContentDir()/File)) || Bytes.Num()<20)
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
                if (Side>0 || TwoHands!=Slice)
                {
                    Swings.Add({Center, Side, Palm, Slice});
                    if (Side>0) ++Forehands;
                    else if (TwoHands) ++Drives;
                    else ++Slices;
                }
            }

            // A long gap can contain an undetected swing. Never run through one.
            if (Last>=0 && Index-Last<3*Rate)
            {
                if (!Slice && Index-Last>Rate*3/2)
                    Recoveries.Add({Start+Last+Rate/2,Center-Rate/2});
                const int32 End = Center-Rate*7/10;
                for (int32 I=Start+Last+Rate*3/5; I+Rate/4<=End; I+=5)
                    Steps.Add({I, End});
            }
            Last = Index;
        }
    }
    return !Reader.IsError() && Reader.AtEnd() && Forehands && (Slice ? Slices : Drives && !Steps.IsEmpty());
}

bool RecordedRally::Library::LoadRuns()
{
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectContentDir()/TEXT("Player/Runs.opt"))) || Bytes.Num()<12)
        return false;
    FMemoryReader Reader(Bytes);
    int32 Magic, Hz, Count;
    Reader << Magic << Hz << Count;
    if (Magic!=0x314e5552 || Hz!=Rate || Count<1) return false;
    SprintStart=Frames.Num();
    for (int I=0;I<Count;++I)
    {
        if (Reader.TotalSize()-Reader.Tell()<4) return false;
        int32 Length;
        Reader << Length;
        if (Length<Rate || int64(Length)*sizeof(Frame)>uint64(Reader.TotalSize()-Reader.Tell())) return false;
        const int Start=Frames.AddUninitialized(Length);
        Reader.Serialize(Frames.GetData()+Start,Length*sizeof(Frame));
        Recoveries.Add({Start,Start+Length});
    }
    for (const auto& Range : Recoveries)
    {
        if (Range.Start>=SprintStart)
        {
            for (int I=Range.Start+100;I<Range.End-100;++I)
            {
                const auto& At=Frames[I];
                const double D=FMath::Sign(Frames[I-60].Velocity().Y);
                const int Foot=D>0 ? 14 : 13;
                if (Frames[I-60].Velocity().Y*D>150 && Frames[I+60].Velocity().Y*D<-120 &&
                    At.Velocity().Y*D>=0 && Frames[I+1].Velocity().Y*D<0 &&
                    At.Joint(Foot).Y*D>40 && At.Joint(Foot).Z<15 &&
                    At.Joint(4).Y-At.Joint(3).Y>22)
                    Turns[Foot-13].Add(I);
            }
        }
        else
        {
            auto Height=[&](int I){ return FMath::Min(Frames[I].Joint(13).Z,Frames[I].Joint(14).Z); };
            for (int I=Range.Start+40;I<Range.End-45;++I)
            {
                const auto& At=Frames[I];
                const auto& Down=Frames[I+25];
                if (Height(I)<17 || At.Velocity().Size2D()>180 || At.Joint(4).Y-At.Joint(3).Y<24 ||
                    Down.Joint(14).Y-Down.Joint(13).Y<48 || At.Joint(9).Z-Down.Joint(9).Z<4) continue;
                bool Peak=true;
                for (int J=I-18;J<=I+18;++J) Peak&=Height(I)>=Height(J);
                if (Peak) { Splits.Add(I); I+=25; }
            }
        }
    }
    UE_LOG(LogTemp,Display,TEXT("Court landings: %d left, %d right, %d splits"),Turns[0].Num(),Turns[1].Num(),Splits.Num());
    return Reader.AtEnd() && !Reader.IsError() && Turns[0].Num() && Turns[1].Num() && Splits.Num();
}

double RecordedRally::Distance(const Frame& Sample, const FQuat& Turn) const
{
    double Cost = 0;
    auto Compare=[&](int Index,const FVector* Rendered)
    {
        for (int Side=0;Side<2;++Side)
        {
            const auto& From=Rendered ? Rendered[Side] : Joints[Index+Side];
            Cost+=FVector::DistSquared(From,Turn.RotateVector(Sample.Joint(Index+Side)))/400.;
        }
    };
    Compare(3,RenderedPose ? RenderedPose->Shoulders : nullptr);
    Compare(13,RenderedPose ? RenderedPose->Ankles : nullptr);
    Compare(19,RenderedPose ? RenderedPose->Palms : nullptr);
    return Cost;
}

RecordedRally::Passage RecordedRally::Run(FVector Velocity, bool Braking) const
{
    const double Speed = Velocity.Size2D();
    const double Lateral = FMath::Abs(Velocity.Y)/Speed;
    const double Recover = Lateral*(1.-FMath::SmoothStep(175.,375.,Speed));
    Passage Choice;
    double Best = BIG_NUMBER;
    auto Consider = [&](int32 Start, int32 End, bool Continue)
    {
        const FVector Pace = (Clips->Frames[Start+20].Velocity()+Clips->Frames[Start+40].Velocity())*.5;
        const double Angle = FMath::Clamp(FMath::Atan2((Pace^Velocity).Z, Pace|Velocity), -1., 1.);
        const FQuat Turn = Continue ? Active.Last().Turn : FQuat(FVector::UpVector, Angle);
        const double Scale = FMath::Clamp(Speed/FMath::Max(1.,Pace.Size2D()), .35, 1.35);
        const double Error = FVector::DistSquared(Velocity, Turn.RotateVector(Pace)*Scale);
        const Frame& Arrival = Clips->Frames[Start+40];
        const FVector Shoulders = Turn.RotateVector(Arrival.Joint(4)-Arrival.Joint(3)).GetSafeNormal2D();
        const FVector Width = Turn.RotateVector(Arrival.Joint(14)-Arrival.Joint(13));
        const double Plant = Braking ? FMath::Square((Width.Y-52.)/19.)+
            FMath::Square((Arrival.Joint(13).Z-13.5)/6.)+FMath::Square((Arrival.Joint(14).Z-13.5)/6.) : 0.;
        const double Cost = Error/3600.+FMath::Square((Scale-1.)*4)+Angle*Angle*3
            + Recover*(30.*(1.-Shoulders.Y)+Plant)
            + (Continue ? 0. : 4.+Distance(Clips->Frames[Start], Turn));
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
    for (const auto& Clip : Clips->Steps) Consider(Clip.Start, Clip.End, false);
    return Choice;
}

RecordedRally::Passage RecordedRally::Landing(const Practice& Game,bool Split,double Time) const
{
    const auto& Options=Split ? Clips->Splits : Clips->Turns[Game.TurnPlant.Side()];
    const int Offset=FMath::RoundToInt(Time*Rate);
    Passage Choice;
    double Best=BIG_NUMBER;
    for (int Pivot : Options)
    {
        const auto& Entry=Clips->Frames[Pivot+Offset];
        const double Cost=Distance(Entry,FQuat::Identity)+FVector::DistSquared2D(Entry.Velocity(),Game.Velocity)/6400.;
        if (Cost>=Best) continue;
        Best=Cost;
        Choice.Pivot=Pivot;
        Choice.Cursor=Pivot+Offset;
        Choice.End=Pivot+(Split ? 45 : 100);
        Choice.Blend=Split ? .12 : FMath::Min(.16,Game.TurnPlant.Duration*.52);
        Choice.Split=Split;
        Choice.Speed=1.;
    }
    return Choice;
}

RecordedRally::Passage RecordedRally::Chase(const Practice& Game)
{
    Practice Future=Game;
    auto Project=[&](int Ticks)
    {
        for (int I=0;I<Ticks;++I)
        {
            Future.Move(Game.PreviousStick);
            ++Future.Frame;
            Future.Swing+=Step;
        }
        return Future.Player-Game.Player;
    };
    const FVector Near=Project(38), Far=Project(39);
    const double Peak=FMath::Max(Game.Velocity.Size2D(),Future.Velocity.Size2D());
    const double RunWeight=FMath::SmoothStep(270.,430.,Peak);
    const auto& Current=Active.Last();
    const FVector Left=Body.Ankle[0]-Game.Player, Right=Body.Ankle[1]-Game.Player;
    const FVector Hand=Body.Wrist[1]-Game.Player;
    Passage Choice;
    double Best=BIG_NUMBER;
    for (const auto& C : Clips->Candidates)
    {
        const bool Continue=Current.Shot==INDEX_NONE && Current.End==C.End && FMath::Abs(Current.Cursor-C.Start)<=2.1;
        const double Angle=FMath::Clamp(FMath::Atan2((C.Far^Far).Z+(C.Near^Near).Z,
            (C.Far|Far)+(C.Near|Near)),-.85,.85);
        const FQuat Turn=Continue ? Current.Turn : FQuat(FVector::UpVector,Angle);
        const double Scale=FMath::Clamp((Far.Size2D()+Near.Size2D())/FMath::Max(1.,C.Far.Size2D()+C.Near.Size2D()),.72,1.24);
        const double Path=FVector::DistSquared2D(Near,Turn.RotateVector(C.Near)*Scale)
            +FVector::DistSquared2D(Far,Turn.RotateVector(C.Far)*Scale);
        const double Entry=FVector::DistSquared2D(Game.Velocity,Turn.RotateVector(Clips->Frames[C.Start].Velocity())*Scale);
        double Cost=Path/225.+Entry/14400.+Angle*Angle*6.+FMath::Square((Scale-1.)*7.)
            + (C.Sprint ? 8.*(1.-RunWeight) : 10.*RunWeight);
        if (!Continue)
        {
            if (Cost>=Best) continue;
            const auto& At=Clips->Frames[C.Start];
            const auto& Ahead=Clips->Frames[C.Start+6];
            if (Turn.RotateVector(At.Joint(4)-At.Joint(3)).Y<-14) continue;
            for (int I=0;I<2;++I)
            {
                const auto Relative=(Ahead.Joint(13+I)-At.Joint(13+I))*(Rate/6.);
                const auto Travel=Game.Velocity+Turn.RotateVector(Relative)*Scale;
                Cost+=FMath::Min(8.,FVector::DistSquared2D(Travel,AnkleSpeed[I])/90000.);
            }
            Cost+=5.+(FVector::DistSquared(Left,Turn.RotateVector(C.Left))
                +FVector::DistSquared(Right,Turn.RotateVector(C.Right)))/625.
                +FVector::DistSquared(Hand,Turn.RotateVector(C.Hand))/1225.
                +Distance(Clips->Frames[C.Start],Turn)*.24;
            if (Current.End==C.End && C.Start<Current.Cursor && C.Start>Current.Cursor-Rate*.35) Cost+=16.;
        }
        if (Cost>=Best) continue;
        Best=Cost;
        Choice=Continue ? Current : Passage{};
        Choice.Cursor=Continue ? Current.Cursor : C.Start;
        Choice.End=C.End;
        Choice.Speed=Scale;
        Choice.Turn=Turn;
        Choice.Blend=.15;
    }
    ++Searches;
    if (Choice.Cursor>=Clips->SprintStart) ++Sprints;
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
    const bool Slice = Game.Return==Stroke::Slice;
    double Best = BIG_NUMBER;
    for (int32 I=0; I<Clips->Swings.Num(); ++I)
    {
        const Swing& Shot = Clips->Swings[I];
        if (Shot.Side!=Game.Side || Shot.Slice!=Slice) continue;
        const int32 Start = Shot.Center+FMath::RoundToInt(PhaseTime*Rate);
        const Frame& At = Clips->Frames[Shot.Center];
        const FQuat Source = At.Racket();
        const double Rise = FMath::Clamp((Goal.Z-Shot.Palm.Z)/Racquet::PalmToCenter,-.78,.78);
        const FVector Axis = (FVector::UpVector^Normal)*(Shot.Side*FMath::Sqrt(1.-Rise*Rise))+FVector::UpVector*Rise;
        const FVector Shift = Goal-Shot.Palm-Axis*Racquet::PalmToCenter;
        const FVector Face = Slice ? Normal+FVector::UpVector*.22 : Normal;
        const FQuat Fit = FRotationMatrix::MakeFromXY(Axis, Face).ToQuat()*Source.Inverse();
        const double Cost = Shift.SizeSquared2D()/225. + FMath::Square(Shift.Z/4.)
            + FVector::DistSquared(Axis,Source.GetAxisX())*12.
            + FVector::DistSquared(Clips->Frames[Start].Velocity(), Game.Velocity)/22500.
            + FVector::DistSquared(At.Velocity(), Plant.Velocity)/14400.
            + Distance(Clips->Frames[Start], FQuat::Identity)*.15;
        if (Cost>=Best) continue;
        Best = Cost;
        Choice.Shot = I;
        Choice.End = Shot.Center+Rate*7/10;
        Choice.Blend = FMath::Clamp(-PhaseTime,Step,.19);
        Choice.Fit = Fit;
        if (Connect) Choice.Shift = Shift;
    }
    return Choice;
}

void RecordedRally::Advance(const Practice& Game, int32 Point, double OpponentIn)
{
    if (Game.Settings.Athletes) return AdvanceAthlete(Game,Point);
    if (Feed!=Point)
    {
        if (Active.Num()!=1 || !Active[0].Ready())
        {
            Active.Reset();
            Active.AddDefaulted();
        }
        SearchIn = TurnIn = 0;
        Feet[0]=Feet[1]={};
        LastPlant=1;
        Gather=0;
        Backhand=INDEX_NONE;
        AnkleSpeed[0]=AnkleSpeed[1]=FVector::ZeroVector;
        RenderedPose.Reset();
        Feed = Point;
    }
    const double Speed = Game.Velocity.Size2D();
    const bool Incoming = Game.State==Phase::Incoming;
    const double Deceleration = -(Game.Velocity.GetSafeNormal2D()|Game.Effort);
    const double Preparation = Game.Assist ? Game.Settings.Help.Preparation*.001 : 0.;
    const double Turn = Incoming && Game.HitFrame && (!Game.Released || Game.Committed) ?
        Game.Side*FMath::SmoothStep(0.,.46,.78+Preparation-Game.ContactIn()) : 0.;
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
    const bool Lab=Clips->NativeGraph || !Clips->Candidates.IsEmpty();
    const bool Cutting=Lab && Game.TurnPlant.Active() && (Game.TurnPlant.Time<.08 || Speed>70);
    if (Lab)
    {
        const bool Read=Incoming && Game.HitFrame && Game.Side<0 && Game.ContactIn()>0 && !Game.Released;
        const double Want=Read ? 1.-FMath::SmoothStep(.56,.95,Game.ContactIn()) : 0.;
        Gather=FMath::FInterpConstantTo(Gather,Want,Step,6.);
        if (Gather==0) Backhand=INDEX_NONE;
        else if (Backhand==INDEX_NONE)
        {
            double Best=BIG_NUMBER;
            for (const auto& Stroke : Clips->Swings)
            {
                if (Stroke.Side>0 || Stroke.Slice) continue;
                const int Index=Stroke.Center-Rate/2;
                const auto& At=Clips->Frames[Index];
                const double Cost=Distance(At,FQuat::Identity)+FVector::DistSquared(At.Joint(7),At.Joint(8))/100.
                    +FMath::Square((At.Joint(8).Z-105.)/8.);
                if (Cost<Best) { Backhand=Index; Best=Cost; }
            }
        }
    }
    const bool CanSplit=Lab && !Cutting && !Loading && !Swinging && Speed<180 && Game.State==Phase::Outgoing;
    if (CanSplit && OpponentIn>0 && OpponentIn<=.15 && !Active.Last().Split)
    {
        Active.Add(Landing(Game,true,-OpponentIn-.035));
        ++SplitSteps;
        SearchIn=0;
    }
    const bool LandingSplit=Active.Last().Split && Active.Last().Cursor<Active.Last().Pivot+30;
    if (Cutting && !Swinging && (!Loading || Game.ContactIn()>.36))
    {
        if (Active.Last().Pivot==INDEX_NONE || Active.Last().Split || Game.TurnPlant.Time<LastPlant)
        {
            Active.Add(Landing(Game,false,Game.TurnPlant.Time));
            ++Cuts;
        }
        Active.Last().Cursor=Active.Last().Pivot+Game.TurnPlant.Time*Rate;
        SearchIn=0;
    }
    else if (Loading || Swinging)
    {
        const int32 Current = Active.Last().Shot;
        const bool ReleasedMiss = Game.Swing<=Step && !Game.Committed && Game.State!=Phase::Outgoing;
        const bool ChangeGrip = Loading && Current!=INDEX_NONE && Clips->Swings[Current].Slice!=(Game.Return==Stroke::Slice);
        const double PhaseTime = Loading ? -FMath::Max(Step,Game.ContactIn()) : SinceHit;
        if (Current==INDEX_NONE || ChangeGrip || (ReleasedMiss && Game.Error<0))
            Active.Add(Prepare(Game,PhaseTime));
        else if (ReleasedMiss)
            Active.Last().LateMiss = true;
        Passage& Clip = Active.Last();
        if (Game.Committed) Clip.Blend = FMath::Min(Clip.Blend, Clip.Age-SinceHit);
        if (Game.State==Phase::Outgoing) Clip.Age = FMath::Max(Clip.Age,Clip.Blend);
        Clip.Cursor = Clips->Swings[Clip.Shot].Center+(Clip.LateMiss ? Game.Swing : PhaseTime)*Rate;
        Clip.Speed = Swinging ? 1. : 0.;
        SearchIn = 0;
    }
    else if (LandingSplit && Speed<230)
    {
        SearchIn=0;
    }
    else if (Clips->NativeGraph || Speed<35 || (Speed<110 && Deceleration>180))
    {
        if (!Active.Last().Ready())
        {
            Passage& Ready = Active.AddDefaulted_GetRef();
            Ready.Blend = Clips->NativeGraph ? .16 : .30;
            FVector Midpoint = (Joints[13]+Joints[14])*.5;
            Midpoint.Z = 0;
            Ready.LoadSide = Midpoint.Y<0 ? 1. : -1.;
            Ready.Shift = (Midpoint-Game.Velocity*.05).GetClampedToMaxSize(7.);
        }
        SearchIn = 0;
    }
    else if (SearchIn<=0)
    {
        const FVector Forecast = (Game.Effort*.07).GetClampedToMaxSize(FMath::Min(60.,Speed*.4));
        const Passage Next = Clips->Candidates.IsEmpty() ? Run(Game.Velocity+Forecast,Deceleration>0) : Chase(Game);
        if (Next.Age>0) Active.Last() = Next;
        else Active.Add(Next);
        SearchIn = .13;
    }
    while (Active.Num()>1 && Active[1].Age>=Active[1].Blend) Active.RemoveAt(0,1,EAllowShrinking::No);
    const bool HasHistory=!Feet[0].Prev.IsNearlyZero();
    const FVector Previous[]={Body.Ankle[0],Body.Ankle[1]};
    Sample(Game);
    if (Lab)
    {
        Support(Game);
        for (int I=0;I<2;++I)
            if (HasHistory)
                AnkleSpeed[I]=FMath::Lerp(AnkleSpeed[I],((Body.Ankle[I]-Previous[I])/Step).GetClampedToMaxSize(1600.),.16);
    }
    LastPlant=Game.TurnPlant.Time;
}

FQuat RecordedRally::Stance(const Passage& Clip, FVector* Out) const
{
    using V = FVector;
    // P10-04, samples 4945–5025. Hip rise (cm) and heel rolls (degrees), softened for stationary feet.
    static const V Keys[] = {{0,0,0},{.5,1,0},{1.6,5,3},{3,7,10},{4,4,14},
        {3.8,2,9},{2.5,0,6},{.8,0,1},{0,0,0}};
    constexpr int Last = UE_ARRAY_COUNT(Keys)-1;
    const double Cycle = FMath::Fmod(Clip.Age/.4,2.);
    const double Lead = Cycle<1. ? Clip.LoadSide : -Clip.LoadSide;
    const double Phase = Cycle<1. ? Cycle : Cycle-1.;
    const int K = FMath::Min(Last-1,FMath::FloorToInt(Phase*Last));
    const V StepPose = FMath::CubicInterp(Keys[K], K ? (Keys[K+1]-Keys[K-1])*.5 : V::ZeroVector,
        Keys[K+1], K+1<Last ? (Keys[K+2]-Keys[K])*.5 : V::ZeroVector, Phase*Last-K);
    const double Energy = 1.-.4*FMath::SmoothStep(.4,1.4,Clip.Age);
    const double Sway = Lead*FMath::Cos(PI*Phase);
    const V Hip = Clip.Shift+V(-5, Sway*5.*Energy+TurnIn*3.5, 82.+(StepPose.X-2.)*Energy);
    const FQuat Turn(V::UpVector, -.11+TurnIn*.38+.075*Sway);
    const V Chest = Hip+Turn.RotateVector(V(16,-1.5*Sway,45));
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
        const double Heel = Energy*FMath::Max(0., Side==Lead ? StepPose.Y : StepPose.Z);
        const V Pivot(16,0,-13.4657);
        const V Ankle = Clip.Shift+V(-Side*3,Side*32,13.4657)+FRotator(0,Side*14,0).RotateVector(
            Pivot-FRotator(-Heel,0,0).RotateVector(Pivot));
        Out[13+I] = Ankle;
        Out[11+I] = BendPoint(Out[9+I],Ankle,Hip+V(48,Side*24,-31),42.572,40.197).Key;
        const V Sole = FRotator(Clips->ShoePitch-Heel,Side*14,0).Vector();
        Out[17+I] = Ankle-Sole*5;
        Out[15+I] = Ankle+Sole*17;
    }
    return Turn*FRotationMatrix::MakeFromXY(V(.65,-.55,.72+.045*Sway),V(-.3,1,.27)).ToQuat();
}

void RecordedRally::Sample(const Practice& Game)
{
    FQuat Racket = FQuat::Identity;
    Grip.SupportGrip = 0;
    double GripHeight = 0;
    for (auto& Clip : Active)
    {
        FVector Target[Points];
        FQuat Hold;
        double Support = 0, Lift = 0;
        if (Clip.Ready()) Hold = Stance(Clip,Target);
        else
        {
            const int32 Index = FMath::FloorToInt(Clip.Cursor);
            const Frame& A = Clips->Frames[Index];
            const Frame& B = Clips->Frames[FMath::Min(Index+1, Clip.End)];
            const double T = Clip.Cursor-Index;
            Hold = Clip.Turn*FQuat::Slerp(A.Racket(),B.Racket(),T);
            FVector Shift{};
            if (Clip.Shot!=INDEX_NONE)
            {
                const Swing& Shot = Clips->Swings[Clip.Shot];
                const double Time = (Clip.Cursor-Shot.Center)/Rate;
                const double Fit = 1.-FMath::SmoothStep(0.,1./6,FMath::Abs(Time));
                Hold = FQuat::Slerp(FQuat::Identity,Clip.Fit,Fit)*Hold;
                Shift = Clip.Shift*(1.-FMath::SmoothStep(0.,.48,FMath::Abs(Time)));
                Lift = Shift.Z;
                Shift.Z = 0;
                if (Shot.Side<0 && !Shot.Slice)
                    Support = FMath::SmoothStep(-.44,-.24,Time)*(1.-FMath::SmoothStep(.08,.23,Time));
            }
            for (int I=0; I<Points; ++I)
                Target[I] = Clip.Turn.RotateVector(FMath::Lerp(A.Joint(I),B.Joint(I),T))+Shift;
        }
        if (Backhand!=INDEX_NONE && Clip.Shot==INDEX_NONE)
        {
            const auto& Carry=Clips->Frames[Backhand];
            const FVector Offset=(Target[3]+Target[4]-Carry.Joint(3)-Carry.Joint(4))*.5;
            for (int I : {3,4,5,6,7,8,19,20})
                Target[I]=FMath::Lerp(Target[I],Carry.Joint(I)+Offset,Gather);
            Hold=FQuat::Slerp(Hold,Carry.Racket(),Gather);
            Support=Gather;
        }
        const double Weight = &Clip==&Active[0] ? 1. : FMath::SmoothStep(0.,Clip.Blend,Clip.Age);
        // Either face normal draws the same strings. Pick one roll for the whole transition.
        const FQuat Flipped = Hold*FQuat(1.,0.,0.,0.);
        if (Clip.Age==0) Clip.FlipFace = FMath::Abs(Racket|Flipped)>FMath::Abs(Racket|Hold);
        Racket = FQuat::Slerp(Racket,Clip.FlipFace ? Flipped : Hold,Weight);
        Grip.SupportGrip = FMath::Lerp(Grip.SupportGrip,Support,Weight);
        GripHeight = FMath::Lerp(GripHeight,Lift,Weight);
        for (int I=0; I<Points; ++I) Joints[I] = FMath::Lerp(Joints[I],Target[I],Weight);
    }
    FVector World[Points];
    for (int I=0; I<Points; ++I) World[I] = Joints[I]+Game.Player;
    Body = PoseFromJoints(World,Clips->ShoePitch);
    if ((Game.Holding || Game.Committed) && Game.ContactIn()>0 && Game.Charge>.45)
    {
        const double Until = Game.ContactIn();
        const double Load = FMath::SmoothStep(.45,1.,Game.Charge)*Game.Balance*
            FMath::SmoothStep(0.,.19,Until)*(1.-FMath::SmoothStep(.24,.52,Until));
        const FVector Sink(0,0,5.5*Load);
        Body.Hip -= Sink;
        Body.Chest -= Sink;
        Body.Head -= Sink;
        for (int I=0; I<2; ++I)
        {
            Body.Shoulder[I] -= Sink;
            Body.Elbow[I] -= Sink;
            Body.Wrist[I] -= Sink;
            const FVector Thigh = Body.Thigh[I], Knee = Body.Knee[I], Ankle = Body.Ankle[I];
            Body.Thigh[I] -= Sink;
            Body.Knee[I] = BendPoint(Body.Thigh[I],Ankle,Knee,FVector::Dist(Thigh,Knee),FVector::Dist(Knee,Ankle)).Key;
        }
    }
    // The grip solver bends the arms around the handle. Changing height must leave the feet planted.
    Body.Wrist[1].Z += GripHeight;
    const double Phase = Game.Holding ? -Game.ContactIn() : Game.Swing-Game.Duration;
    if (!Game.Racket.Normal.IsNearlyZero() && FMath::Abs(Phase)<.075 && (Game.Committed || Game.Holding || Game.State==Phase::Outgoing))
    {
        const auto& Impact = Game.Racket;
        const double Match = 1.-FMath::SmoothStep(.004,.075,FMath::Abs(Phase));
        const FVector Face = (Impact.Normal|Racket.GetAxisY())<0 ? -Impact.Normal : Impact.Normal;
        const FQuat AtBall = FRotationMatrix::MakeFromXY(Impact.Axis,Face).ToQuat();
        const FVector Centre = Body.Wrist[1]+Body.HandDirection[1]*8.5+Racket.GetAxisX()*Racquet::PalmToCenter;
        const FVector Sweep = Impact.Centre+Impact.Velocity*Phase;
        Racket = FQuat::Slerp(Racket,AtBall,Match);
        Body.Wrist[1] = FMath::Lerp(Centre,Sweep,Match)-Racket.GetAxisX()*Racquet::PalmToCenter-Body.HandDirection[1]*8.5;
    }
    Grip.Axis = Racket.GetAxisX();
    Grip.Face = Racket.GetAxisY();
    HoldRecordedRacket(Body,Grip);
}

void RecordedRally::Support(const Practice& Game)
{
    const auto& Plant=Game.TurnPlant;
    const FVector Pivot(15,0,-13.4657);
    if (Plant.Active() && Plant.Time<LastPlant)
    {
        const double Side=Plant.Side() ? 1. : -1.;
        const double Width=42.+6.*FMath::SmoothStep(250.,500.,FMath::Abs(Plant.Entry));
        Brace=FVector(Game.Player.X+Game.Velocity.X*Plant.Duration*.5,Plant.StopY+Side*Width,13.4657)
            +FRotator(0,Side*12.,0).RotateVector(Pivot);
    }
    for (int I=0;I<2;++I)
    {
        auto& Foot=Feet[I];
        auto& Rotation=Body.Foot[I];
        if (Plant.Active() && I==Plant.Side())
        {
            auto Flat=Rotation.Rotator();
            Flat.Pitch=FMath::Min(Flat.Pitch,0.);
            const double Load=FMath::SmoothStep(-.18,-.09,Plant.Time)*(1.-FMath::SmoothStep(.08,.2,Plant.Time));
            Rotation=FQuat::Slerp(Rotation,Flat.Quaternion(),Load);
        }
        const FVector Toe=Rotation.RotateVector(Pivot);
        const FVector Heel=Rotation.RotateVector(FVector(-6,0,-13.4657));
        const FVector Raw=Body.Ankle[I]+Toe;
        const double Height=Body.Ankle[I].Z+FMath::Min(Toe.Z,Heel.Z);
        const double Speed=FVector::Dist2D(Raw,Foot.Prev)/Step;
        Foot.Prev=Raw;
        if (Foot.Planted && (Height>4 || Speed>240 || FVector::Dist2D(Foot.Anchor,Raw)>10)) Foot.Planted=false;
        if (!Foot.Planted && Height<2.5 && Speed<95)
        {
            Foot.Anchor=Raw;
            Foot.Planted=true;
        }
        FVector Target=Body.Ankle[I];
        if (Foot.Planted)
        {
            const double Weight=1.-FMath::SmoothStep(4.,10.,FVector::Dist2D(Foot.Anchor,Raw));
            Target=FMath::Lerp(Target,Foot.Anchor-Toe,Weight);
            Target.Z=Body.Ankle[I].Z-Height*(1.-FMath::SmoothStep(1.,4.,Height));
        }
        if (Plant.Active() && I==Plant.Side())
        {
            const double Weight=FMath::SmoothStep(-.19,-.095,Plant.Time)*(1.-FMath::SmoothStep(.085,.22,Plant.Time));
            Target=FMath::Lerp(Target,Brace-Toe,Weight);
            Foot.Planted=false;
        }
        Target.Z=FMath::Max(Target.Z,-FMath::Min(Toe.Z,Heel.Z));
        if (Target.Equals(Body.Ankle[I],.001)) continue;
        const FVector Top=Body.Thigh[I];
        const auto Leg=BendPoint(Top,Target,Body.Knee[I],42.572,40.197);
        Body.Knee[I]=Leg.Key;
        Body.Ankle[I]=Leg.Value;
    }
}

RecordedRally::TimedAction RecordedRally::GraphAction() const
{
    if (AthleteAction) return AthleteAction.GetValue();
    TimedAction Result;
    Result.Brace=Brace;
    Result.Carry=Gather;
    double Remaining=1;
    for (int I=Active.Num()-1;I>=0;--I)
    {
        const auto& Clip=Active[I];
        const double Alpha=I ? FMath::SmoothStep(0.,Clip.Blend,Clip.Age) : 1.;
        const double Weight=Remaining*Alpha;
        Remaining*=1.-Alpha;
        if (Clip.Ready() || Weight<=Result.Weight) continue;
        Result.Time=Clip.Cursor/Rate;
        Result.Weight=Weight;
        Result.Contact=0;
        if (Clip.Shot!=INDEX_NONE)
        {
            const double Phase=(Clip.Cursor-Clips->Swings[Clip.Shot].Center)/Rate;
            Result.Contact=Weight*(1.-FMath::SmoothStep(.035,.185,FMath::Abs(Phase)));
        }
    }
    Result.Carry*=1.-Result.Weight;
    return Result;
}

void RecordedRally::Draw(UProceduralMeshComponent& Athlete, bool Far) const
{
    static thread_local Surface Skins[2];
    Surface& Skin = Skins[int(Far)];
    Skin.BeginFrame(!Athlete.GetNumSections());
    DrawSkin(Skin,Body,Far);
    DrawRacket(Skin,Grip);
    Skin.Apply(Athlete);
}
}
