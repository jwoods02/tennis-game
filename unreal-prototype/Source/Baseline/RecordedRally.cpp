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

void RecordedRally::Advance(const Practice& Game, int32 Point)
{
    if (Feed!=Point)
    {
        if (Active.Num()!=1 || !Active[0].Ready())
        {
            Active.Reset();
            Active.AddDefaulted();
        }
        SearchIn = TurnIn = 0;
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
    if (Loading || Swinging)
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
    else if (Speed<35 || (Speed<110 && Deceleration>180))
    {
        if (!Active.Last().Ready())
        {
            Passage& Ready = Active.AddDefaulted_GetRef();
            Ready.Blend = .30;
            FVector Feet = (Joints[13]+Joints[14])*.5;
            Feet.Z = 0;
            Ready.LoadSide = Feet.Y<0 ? 1. : -1.;
            Ready.Shift = (Feet-Game.Velocity*.05).GetClampedToMaxSize(7.);
        }
        SearchIn = 0;
    }
    else if (SearchIn<=0)
    {
        const FVector Forecast = (Game.Effort*.07).GetClampedToMaxSize(FMath::Min(60.,Speed*.4));
        const Passage Next = Run(Game.Velocity+Forecast,Deceleration>0);
        if (Next.Age>0) Active.Last() = Next;
        else Active.Add(Next);
        SearchIn = .13;
    }
    while (Active.Num()>1 && Active[1].Age>=Active[1].Blend) Active.RemoveAt(0,1,EAllowShrinking::No);
    Sample(Game);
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
