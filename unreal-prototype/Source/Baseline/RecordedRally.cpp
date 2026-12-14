#include "RecordedRally.h"
#include "Athlete.h"
#include "AthleteSurface.h"
#include "ContinuousCapture.h"
#include "Skin.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"

namespace Tennis
{
namespace
{
constexpr double SampleRate = 200;
constexpr int32 Points = 21;
constexpr double FadeTime = .2;
constexpr int32 ElbowR = 6, WristR = 8, PalmR = 20;
const FVector Home(-1250, 0, 0);
}

FVector RecordedRally::Take::Where(double Cursor) const
{
    const double C = FMath::Clamp(Cursor, 0., double(Count-1));
    const int32 A = FMath::Min(FMath::FloorToInt(C), Count-2);
    auto At = [&](int32 I) { return FVector(Path[2*I], Path[2*I+1], 0)*.1; };
    return FMath::Lerp(At(A), At(A+1), C-A);
}

// A moment after the first stroke has finished, with time for a ball to reach the second.
int32 RecordedRally::Take::LeadIn() const
{
    return FMath::Max(Strokes[0].Frame+80, Strokes[1].Frame-400);
}

void RecordedRally::Take::Read(double Cursor, FVector Anchor, FVector* Out) const
{
    const double C = FMath::Clamp(Cursor, 0., double(Count-1));
    const int32 A = FMath::Min(FMath::FloorToInt(C), Count-2);
    const FVector Body = Anchor + Where(C);
    for (int32 J = 0; J < Points; ++J)
    {
        const int16* P = &Joints[(A*Points+J)*3];
        const int16* Q = P + Points*3;
        Out[J] = Body + FMath::Lerp(FVector(P[0], P[1], P[2]), FVector(Q[0], Q[1], Q[2]), C-A)*.1;
    }
}

bool RecordedRally::Load()
{
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectContentDir()/TEXT("Player/Rally.opt"))) || Bytes.Num() < 16)
        return false;
    FMemoryReader Reader(Bytes);
    int32 Magic, Rate, Count, Number;
    Reader << Magic << Rate << Count << Number;
    if (Magic != 0x31594c52 || Rate != SampleRate || Count != Points || Number < 1 || Number > 100) return false;
    for (int32 T = 0; T < Number; ++T)
    {
        Take& Clip = Takes.AddDefaulted_GetRef();
        int32 Strokes;
        Reader << Clip.Count << Clip.ShoePitch << Strokes;
        if (Reader.IsError() || Clip.Count < 2 || Strokes < 1 || Strokes > 100 ||
            int64(Clip.Count)*(Points*3+2)*2 > Reader.TotalSize()-Reader.Tell()) return false;
        Clip.Joints.SetNumUninitialized(Clip.Count*Points*3);
        Clip.Path.SetNumUninitialized(Clip.Count*2);
        Reader.Serialize(Clip.Joints.GetData(), Clip.Joints.Num()*sizeof(int16));
        Reader.Serialize(Clip.Path.GetData(), Clip.Path.Num()*sizeof(int16));
        for (int32 S = 0; S < Strokes; ++S)
        {
            Stroke& Hit = Clip.Strokes.AddDefaulted_GetRef();
            FVector3f Contact;
            int32 Edges;
            Reader << Hit.Frame << Hit.Side << Contact << Edges;
            if (Reader.IsError() || Edges < 0 || Edges > 1000) return false;
            if (S == Strokes-1 && Strokes < 2) return false;
            Hit.Contact = FVector(Contact);
            Hit.Next.SetNumUninitialized(Edges);
            Reader.Serialize(Hit.Next.GetData(), Edges*sizeof(Edge));
        }
    }
    if (Reader.IsError() || !Reader.AtEnd()) return false;
    for (const Take& Clip : Takes)
        for (const Stroke& Hit : Clip.Strokes)
            for (const Edge& E : Hit.Next)
                if (!Takes.IsValidIndex(E.Take) || !Takes[E.Take].Strokes.IsValidIndex(E.Stroke)) return false;
    UE_LOG(LogTemp, Display, TEXT("Recorded rally: %d takes. Motion adapted from Emmerson, Needham, Williams and Colyer (2026), https://doi.org/10.6084/m9.figshare.32085123.v1 CC BY 4.0"), Takes.Num());
    Now.Take = Random.RandRange(0, Takes.Num()-1);
    Now.Anchor = Home;
    Now.Cursor = Takes[Now.Take].LeadIn();
    Aim(Now.Take, 1);
    return true;
}

FVector RecordedRally::Root() const
{
    return Now.Anchor + Takes[Now.Take].Where(Now.Cursor);
}

// Sets the stroke to play next and works out the feed that meets it.
void RecordedRally::Aim(int32 InTake, int32 Index)
{
    GoalTake = InTake;
    Goal = Index;
    const Stroke& Hit = Takes[InTake].Strokes[Index];
    Play At = Now;
    double Wait = Hit.Frame-Now.Cursor;
    if (Pending)
    {
        const FVector Here = Now.Anchor + Takes[Now.Take].Where(Pending->Out);
        At = {Pending->Take, double(Pending->In), Here-Takes[Pending->Take].Where(Pending->In)};
        Wait = Pending->Out-Now.Cursor + Hit.Frame-Pending->In;
    }
    Plan(At, Index, Clock+Wait/SampleRate, Conditions{});
}

void RecordedRally::Plan(const Play& At, int32 Index, double Contact, const Conditions& Court)
{
    const Take& Clip = Takes[At.Take];
    const Stroke& Hit = Clip.Strokes[Index];
    const FVector Body = At.Anchor + Clip.Where(Hit.Frame);
    const FVector Strings(Body.X+Hit.Contact.X, Body.Y+Hit.Contact.Y, FMath::Clamp(Hit.Contact.Z, 45., 150.));
    const FVector From(1120, Random.FRandRange(-220.f, 220.f), 125);
    const FVector Line = (Strings-From).GetSafeNormal2D();
    const double Available = Contact-Clock-.05;
    double Least = 1.e9;
    Feed Chosen{};
    for (double Speed : {1900., 2200., 2500., 2900.})
    {
        for (double Short = 90; Short <= 560; Short += 10)
        {
            const Ball Start = Ball::Launch(From, FVector(Strings.X, Strings.Y, 0)-Line*Short, Speed, 42, Court);
            Ball Flight = Start;
            int32 Frame = 1;
            for (; Frame < 720; ++Frame)
                if (Flight.Advance() == Event::Net || Flight.Bounces > 1 || (Flight.Bounces == 1 && Flight.P.X <= Strings.X)) break;
            if (Flight.Bounces != 1 || Flight.P.X > Strings.X) continue;
            const double Miss = FMath::Abs(Flight.P.Z-Strings.Z) + (Frame*Step > Available ? 1000 : 0);
            if (Miss >= Least) continue;
            Least = Miss;
            Chosen = {Start, Contact-Frame*Step, Frame, Hit.Side};
        }
        if (Least < 4) break;
    }
    Next = Chosen;
}

void RecordedRally::Pin(Practice& Game) const
{
    if (!Game.Path.IsValidIndex(HitFrame)) return;
    Game.HitFrame = HitFrame;
    Game.Side = Side;
    Game.Contact = Game.Path[HitFrame];
    Game.Setup = FVector(Game.Contact.X-50, Game.Contact.Y-(Side > 0 ? 99 : -81), 0);
    Game.ReleaseIn = Game.ContactIn()-Windup;
    // The recorded athlete is always where the stroke needs them. Timing and aim decide the shot.
    Game.Player = Game.Setup;
    Game.Velocity = (Takes[Now.Take].Where(Now.Cursor+1)-Takes[Now.Take].Where(Now.Cursor))*SampleRate;
}

void RecordedRally::Serve(Practice& Game)
{
    if (Game.State == Phase::Incoming || Game.State == Phase::Outgoing) Tail = Game.B;
    HitFrame = Next->HitFrame;
    Side = Next->Side;
    Game.B = Next->Flight;
    Next.Reset();
    Game.Frame = Game.HitFrame = 0;
    Game.Predict();
    Game.State = Phase::Incoming;
    Game.Holding = Game.Committed = Game.Released = false;
    Game.Charge = Game.Pace = Game.Error = 0;
    Game.Aim = FVector::ZeroVector;
    Game.Feedback.Reset();
    Game.MissReason.Reset();
    Game.Return = Tennis::Stroke(Game.Settings.Get(Setting::Return));
    Game.Assist = true;
    ++Game.FeedNumber;
    Landed = false;
    Pin(Game);
}

void RecordedRally::Judge(Practice& Game, Event Bounce)
{
    if (Landed) return;
    const FVector At = Game.B.Bounce;
    const bool In = Bounce == Event::Bounce && At.X > 0 && At.X < Baseline+BallRadius && FMath::Abs(At.Y) < Sideline+BallRadius;
    Landed = true;
    Streak = In ? Streak+1 : 0;
    Best = FMath::Max(Best, Streak);
    Game.Feedback += Bounce == Event::Net ? TEXT("   /   Net") : In ?
        *FString::Printf(TEXT("   /   In, %.1f m short of the baseline"), (Baseline-At.X)*.01) : TEXT("   /   Out");
}

Event RecordedRally::Advance(Practice& Game, bool Held, FVector Stick)
{
    Clock += Step;
    Fade += Step;
    Now.Cursor += SampleRate*Step;
    Before.Cursor += SampleRate*Step;
    if (Pending && Now.Cursor >= Pending->Out)
    {
        Before = Now;
        const FVector Here = Now.Anchor + Takes[Now.Take].Where(Pending->Out);
        Now = {Pending->Take, Pending->In+Now.Cursor-Pending->Out, Here-Takes[Pending->Take].Where(Pending->In)};
        Fade = 0;
        Pending.Reset();
    }
    if (!Pending && Now.Take == GoalTake && Now.Cursor >= Takes[GoalTake].Strokes[Goal].Frame)
    {
        // Choose what follows this stroke. Prefer the options that bring the athlete back towards the middle.
        const Stroke& Hit = Takes[GoalTake].Strokes[Goal];
        const FVector Here = Root();
        const Edge* Choice = nullptr;
        double Least = 1.e9;
        for (const Edge& E : Hit.Next)
        {
            const Take& To = Takes[E.Take];
            const int32 Frame = To.Strokes[E.Stroke].Frame;
            const FVector Travel = E.Out < 0 ? To.Where(Frame)-To.Where(Now.Cursor) :
                Takes[Now.Take].Where(E.Out)-Takes[Now.Take].Where(Now.Cursor)+To.Where(Frame)-To.Where(E.In);
            const FVector There = Here+Travel-Home;
            const double Stray = FMath::Max(0., FMath::Abs(There.Y)-330)+2*FMath::Max(0., FMath::Abs(There.X)-90);
            const double Cost = Stray+Random.FRandRange(0.f, 60.f);
            if (Cost >= Least) continue;
            Least = Cost;
            Choice = &E;
        }
        if (Choice)
        {
            if (Choice->Out >= 0) Pending = *Choice;
            Aim(Choice->Take, Choice->Stroke);
        }
        else
        {
            // No clean way on from this stroke. Start another take from its lead-in.
            const int32 Other = (Now.Take+1+Random.RandRange(0, Takes.Num()-2))%Takes.Num();
            Pending = Edge{int32(Now.Cursor)+120, Other, Takes[Other].LeadIn(), 1};
            Aim(Other, 1);
        }
    }
    if (Next && Clock >= Next->LaunchAt) Serve(Game);
    if (Tail && (Tail->Advance() == Event::Net || Tail->Bounces > 1 || FMath::Abs(Tail->P.X) > 2200)) Tail.Reset();

    const bool Incoming = Game.State == Phase::Incoming;
    if (Incoming) Pin(Game);
    if (Incoming && Held && !WasHeld)
    {
        Game.Press();
        Pin(Game);
    }
    if (!Held && Game.Holding) Game.Release();
    WasHeld = Held;
    const bool Swung = Game.Committed || Game.Released;
    Event Result = Game.Tick(Game.Holding ? Stick : FVector::ZeroVector);
    if (Result == Event::Hit)
    {
        const FVector Racket = Strings();
        UE_LOG(LogTemp, Display, TEXT("Recorded hit: strings %.1f cm from the ball at %.0f cm high, %.0f km/h"),
            FVector::Dist(Racket, Game.Contact), Game.Contact.Z, Game.Pace);
        UE_LOG(LogTemp, Log, TEXT("Recorded detail: clock %.3f take %d cursor %.1f goal %d/%d strings %s ball %s frame %d of %d"),
            Clock, Now.Take, Now.Cursor, GoalTake, Goal, *Racket.ToCompactString(), *Game.Contact.ToCompactString(), Game.Frame, HitFrame);
    }
    if (Incoming && Game.State == Phase::Incoming)
    {
        Pin(Game);
        if (Game.Frame == HitFrame+13 && Game.Feedback.IsEmpty())
        {
            Game.Feedback = Swung && !Game.MissReason.IsEmpty() ? Game.MissReason : FString(TEXT("No swing"));
            Streak = 0;
        }
        if (Game.B.Bounces > 1 || Game.B.P.X < -1700) Game.State = Phase::Result;
    }
    else if (Game.State == Phase::Outgoing && !Incoming)
    {
        const Event Flight = Game.B.Advance();
        if (Flight == Event::Bounce || Flight == Event::Net)
        {
            Judge(Game, Flight);
            Result = Flight;
        }
        if (Flight == Event::Net || Game.B.Bounces > 1 || Game.B.P.X > 2200) Game.State = Phase::Result;
    }
    return Result;
}

// The current pose, cross-faded for a fifth of a second after a cut. Returns the shoe pitch.
float RecordedRally::Sample(FVector* Joints) const
{
    Takes[Now.Take].Read(Now.Cursor, Now.Anchor, Joints);
    if (Fade >= FadeTime) return Takes[Now.Take].ShoePitch;
    FVector Old[Points];
    Takes[Before.Take].Read(Before.Cursor, Before.Anchor, Old);
    const double T = Fade/FadeTime, Keep = 1-T*T*T*(T*(6*T-15)+10);
    for (int32 J = 0; J < Points; ++J) Joints[J] = FMath::Lerp(Joints[J], Old[J], Keep);
    return FMath::Lerp(Takes[Now.Take].ShoePitch, Takes[Before.Take].ShoePitch, float(Keep));
}

// The recordings have no racket. Continue the line of the right forearm and hand.
static FVector RacketAxis(const FVector* Joints)
{
    return ((Joints[WristR]-Joints[ElbowR]).GetSafeNormal()+(Joints[PalmR]-Joints[WristR]).GetSafeNormal()).GetSafeNormal();
}

FVector RecordedRally::Strings() const
{
    FVector Joints[Points];
    Sample(Joints);
    return Joints[PalmR]+RacketAxis(Joints)*Racquet::PalmToCenter;
}

void RecordedRally::Draw(UProceduralMeshComponent& Athlete) const
{
    FVector Joints[Points];
    const HumanPose Body = PoseFromJoints(Joints, Sample(Joints));

    Pose Grip;
    const FVector Axis = RacketAxis(Joints);
    Grip.Hands[1] = Joints[PalmR];
    Grip.Axis = Axis;
    Grip.Racket = Joints[PalmR]+Axis*Racquet::PalmToCenter;
    const FVector Face = FVector::VectorPlaneProject(FVector::ForwardVector, Axis);
    Grip.Face = Face.SizeSquared() > .01 ? Face.GetSafeNormal() : FVector::VectorPlaneProject(FVector::UpVector, Axis).GetSafeNormal();

    static thread_local Surface Skin;
    Skin.BeginFrame(!Athlete.GetNumSections());
    DrawSkin(Skin, Body, false);
    DrawRacket(Skin, Grip);
    Skin.Apply(Athlete);
}

FString RecordedRally::Title() const
{
    return FString::Printf(TEXT("RECORDED RALLY     In a row %d     Best %d"), Streak, Best);
}
}
