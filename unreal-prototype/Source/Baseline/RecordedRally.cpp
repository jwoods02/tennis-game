#include "RecordedRally.h"
#include "AthleteSurface.h"
#include "ContinuousCapture.h"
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

    double Best = BIG_NUMBER;
    bool Wings[2]{};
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
                Swings.Add({Center, Side, Palm});
                Wings[Side>0] = true;
            }

            // A long gap can contain an undetected swing. Never run through one.
            if (Last>=0 && Index-Last<3*Rate)
            {
                const int32 End = Center-Rate*7/10;
                for (int32 I=Start+Last+Rate*3/5; I<=End; I+=5)
                {
                    if (I+Rate/4<=End) Steps.Add({I, End});
                    const Frame& F = Frames[I];
                    const double Score = FVector::DistSquared(F.Joint(13), FVector(0,-30,13.5))
                        + FVector::DistSquared(F.Joint(14), FVector(0,30,13.5))
                        + FMath::Square(F.Joint(3).X-F.Joint(4).X) + FMath::Square(F.Joint(0).Y)
                        + FMath::Square(F.Joint(9).Z-78);
                    if (Score<Best)
                    {
                        Best = Score;
                        Idle.Cursor = Idle.End = I;
                    }
                }
            }
            Last = Index;
        }
    }
    UE_LOG(LogTemp, Display, TEXT("Recorded rally: %d swings, %d steps. Motion adapted from Emmerson, Needham, Williams and Colyer (2026), https://doi.org/10.6084/m9.figshare.32085123.v1 CC BY 4.0 https://creativecommons.org/licenses/by/4.0/"), Swings.Num(), Steps.Num());
    UE_LOG(LogTemp, Display, TEXT("The used tennis motion capture dataset was obtained from https://tennisdb.cs.pollub.pl at the Lublin University of Technology."));
    return !Reader.IsError() && Reader.AtEnd() && Wings[0] && Wings[1] && !Steps.IsEmpty();
}

double RecordedRally::Distance(const Frame& Sample, const FQuat& Turn) const
{
    double Cost = 0;
    for (int I : {3,4,13,14,19,20})
        Cost += FVector::DistSquared(Joints[I], Turn.RotateVector(Sample.Joint(I)))/400.;
    return Cost;
}

RecordedRally::Passage RecordedRally::Run(FVector Velocity) const
{
    const double Speed = Velocity.Size2D();
    if (Speed<45) return Idle;
    Passage Choice;
    double Best = BIG_NUMBER;
    auto Consider = [&](int32 Start, int32 End, bool Continue)
    {
        const FVector Pace = (Frames[Start+20].Velocity()+Frames[Start+40].Velocity())*.5;
        const double Angle = FMath::Clamp(FMath::Atan2((Pace^Velocity).Z, Pace|Velocity), -1., 1.);
        const FQuat Turn = Continue ? Active.Last().Turn : FQuat(FVector::UpVector, Angle);
        const double Scale = FMath::Clamp(Speed/FMath::Max(1.,Pace.Size2D()), .65, 1.35);
        const double Error = FVector::DistSquared(Velocity, Turn.RotateVector(Pace)*Scale);
        const double Cost = Error/3600.+FMath::Square((Scale-1.)*6)+Angle*Angle*3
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
        if (Shot.Side!=Game.Side) continue;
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

void RecordedRally::Advance(const Practice& Game)
{
    if (Feed!=Game.FeedNumber)
    {
        Active.Reset();
        Active.Add(Idle);
        SearchIn = 0;
        Feed = Game.FeedNumber;
    }
    for (auto& Clip : Active)
    {
        Clip.Age += Step;
        Clip.Cursor = FMath::Min(Clip.Cursor+Clip.Speed*Step*Rate, double(Clip.End));
    }
    SearchIn -= Step;
    const double SinceHit = Game.Swing-Game.Duration;
    const bool Swinging = SinceHit<.43;
    const bool Loading = Game.Holding && Game.HitFrame && Game.ContactIn()<=.68;
    if (Loading || Swinging)
    {
        constexpr double Wait = .095;
        double PhaseTime = SinceHit;
        if (Loading) PhaseTime = -FMath::Max(Wait,Game.ContactIn());
        else if (SinceHit<0 && Game.Duration<Wait) PhaseTime *= Wait/Game.Duration;
        if (Active.Last().Shot==INDEX_NONE || (Game.Swing<=Step && !Game.Committed && Game.State!=Phase::Outgoing))
            Active.Add(Prepare(Game,PhaseTime));
        Passage& Clip = Active.Last();
        if (Game.Committed) Clip.Blend = FMath::Min(Clip.Blend, Clip.Age-SinceHit);
        if (Game.State==Phase::Outgoing) Clip.Age = FMath::Max(Clip.Age,Clip.Blend);
        Clip.Cursor = Swings[Clip.Shot].Center+PhaseTime*Rate;
        Clip.Speed = Swinging ? 1. : 0.;
        SearchIn = 0;
    }
    else if (SearchIn<=0)
    {
        Passage Next = Run(Game.Velocity);
        if (Next.Age>0) Active.Last() = Next;
        else if (Next.Speed>0 || Active.Last().Speed>0 || Active.Last().Shot!=INDEX_NONE)
            Active.Add(Next);
        SearchIn = Next.Speed>0 ? .15 : .04;
    }
    while (Active.Num()>1 && Active[1].Age>=Active[1].Blend) Active.RemoveAt(0,1,EAllowShrinking::No);
    Sample(Game);
}

void RecordedRally::Sample(const Practice& Game)
{
    FQuat Racket = FQuat::Identity;
    for (const auto& Clip : Active)
    {
        const int32 Index = FMath::FloorToInt(Clip.Cursor);
        const Frame& A = Frames[Index];
        const Frame& B = Frames[FMath::Min(Index+1, Clip.End)];
        const double T = Clip.Cursor-Index;
        FQuat Hold = Clip.Turn*FQuat::Slerp(A.Racket(),B.Racket(),T);
        FVector Shift{};
        if (Clip.Shot!=INDEX_NONE)
        {
            const double Time = (Clip.Cursor-Swings[Clip.Shot].Center)/Rate;
            const double Fit = 1.-FMath::SmoothStep(0.,1./6,FMath::Abs(Time));
            Hold = FQuat::Slerp(FQuat::Identity,Clip.Fit,Fit)*Hold;
            Shift = Clip.Shift*(1.-FMath::SmoothStep(0.,.48,FMath::Abs(Time)));
        }
        const double Weight = &Clip==&Active[0] ? 1. : FMath::SmoothStep(0.,Clip.Blend,Clip.Age);
        Racket = FQuat::Slerp(Racket,Hold,Weight);
        for (int I=0; I<Points; ++I)
        {
            const FVector Joint = Clip.Turn.RotateVector(FMath::Lerp(A.Joint(I),B.Joint(I),T))+Shift;
            Joints[I] = FMath::Lerp(Joints[I],Joint,Weight);
        }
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
