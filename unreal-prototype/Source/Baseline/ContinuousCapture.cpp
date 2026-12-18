#include "ContinuousCapture.h"
#include "Athlete.h"
#include "AthleteSurface.h"
#include "Skin.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/FileHelper.h"
#include "Serialization/MemoryReader.h"
#include "UnrealClient.h"

namespace Tennis
{
namespace
{
constexpr double SampleRate = 200;
constexpr double BaselineX = -1250;
enum MarkerIndex
{
    Nose, EarL, EarR, ShoulderL, ShoulderR, ElbowL, ElbowR, WristL, WristR, HipL, HipR,
    KneeL, KneeR, AnkleL, AnkleR, ToeL, ToeR, HeelL, HeelR, PalmL, PalmR, MarkerCount
};
struct CaptureView
{
    const TCHAR* Name;
    FVector Position;
    FRotator Rotation;
    float FieldOfView;
};
const CaptureView Views[] = {
    {TEXT("Baseline"), {BaselineX-495,0,202}, {-13,0,0}, 76},
    {TEXT("Three-quarter right"), {BaselineX-530,390,212}, {-11,-31,0}, 63},
    {TEXT("Front"), {BaselineX+655,0,184}, {-8,180,0}, 60},
    {TEXT("Gameplay"), {-2380,0,825}, {-27.5,0,0}, 60},
    {TEXT("Three-quarter left"), {BaselineX-530,-390,212}, {-11,31,0}, 63},
};
}

bool ContinuousCapture::Load(const FString& Path)
{
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes, *Path) || Bytes.Num() < 16) return false;
    FMemoryReader Reader(Bytes);
    int32 Magic, Rate, Points, Count;
    Reader << Magic << Rate << Points << Count;
    static_assert(sizeof(Frame) == MarkerCount*3*sizeof(int16));
    static_assert(sizeof(RacketFrame) == 6*sizeof(int16));
    const bool HasRacket = Magic == 0x334e5443;
    const bool HasBall = Magic == 0x324e5443 || HasRacket;
    if ((Magic != 0x314e5443 && !HasBall) || Rate != SampleRate || Points != MarkerCount || Count < 1 || Count > 100) return false;
    const int64 BytesPerFrame = sizeof(Frame) + (HasBall ? 3*sizeof(int16) : 0) + (HasRacket ? sizeof(RacketFrame) : 0);
    for (int32 Index = 0; Index < Count; ++Index)
    {
        if (Reader.TotalSize() - Reader.Tell() < 16) return false;
        Take& Clip = Takes.AddDefaulted_GetRef();
        int32 Frames;
        Reader << Clip.Player << Clip.Start << Frames << Clip.ShoePitch;
        if (!FMath::IsFinite(Clip.ShoePitch) || Frames < 2 ||
            Frames > (Reader.TotalSize() - Reader.Tell()) / BytesPerFrame) return false;
        Clip.Frames.SetNumUninitialized(Frames);
        Reader.Serialize(Clip.Frames.GetData(), Frames*sizeof(Frame));
        if (HasBall)
        {
            Clip.Ball.SetNumUninitialized(Frames*3);
            Reader.Serialize(Clip.Ball.GetData(), Frames*3*sizeof(int16));
        }
        if (HasRacket)
        {
            Clip.Racket.SetNumUninitialized(Frames);
            Reader.Serialize(Clip.Racket.GetData(), Frames*sizeof(RacketFrame));
        }
        UE_LOG(LogTemp, Display, TEXT("Court capture P%02d: %d frames from %d at %d Hz"),
            Clip.Player, Frames, Clip.Start, Rate);
    }
    UE_LOG(LogTemp, Display, TEXT("Continuous motion adapted from Emmerson, Needham, Williams and Colyer (2026), https://doi.org/10.6084/m9.figshare.32085123.v1 CC BY 4.0 https://creativecommons.org/licenses/by/4.0/"));
    if (HasRacket)
        UE_LOG(LogTemp, Display, TEXT("The used tennis motion capture dataset was obtained from https://tennisdb.cs.pollub.pl at the Lublin University of Technology."));
    return !Reader.IsError() && Reader.AtEnd();
}

HumanPose PoseFromJoints(const FVector* Joints, float ShoePitch)
{
    auto Joint = [&](int32 Marker) { return Joints[Marker]; };

    HumanPose P{};
    const FVector Ears = (Joint(EarL)+Joint(EarR))*.5;
    const FVector Shoulders = (Joint(ShoulderL)+Joint(ShoulderR))*.5;
    P.Hip = (Joint(HipL)+Joint(HipR))*.5;
    const FVector Spine = (Shoulders-P.Hip).GetSafeNormal();
    P.Pelvis = FRotationMatrix::MakeFromYZ(Joint(HipR)-Joint(HipL), FVector::UpVector).ToQuat();
    P.Torso = FRotationMatrix::MakeFromYZ(Joint(ShoulderR)-Joint(ShoulderL), Spine).ToQuat();
    P.Look = FRotationMatrix::MakeFromYX(Joint(EarR)-Joint(EarL), Joint(Nose)-Ears).ToQuat();
    P.Chest = P.Hip + Spine*48;
    P.Head = P.Chest + (Ears-Shoulders).GetSafeNormal()*22;
    for (int i = 0; i < 2; ++i)
    {
        const double Side = i ? 1. : -1.;
        P.Shoulder[i] = P.Chest + P.Torso.GetAxisY()*(20*Side);
        P.Elbow[i] = P.Shoulder[i] + (Joint(ElbowL+i)-Joint(ShoulderL+i)).GetSafeNormal()*30.34;
        P.Wrist[i] = P.Elbow[i] + (Joint(WristL+i)-Joint(ElbowL+i)).GetSafeNormal()*26.975;
        P.HandDirection[i] = (Joint(PalmL+i)-Joint(WristL+i)).GetSafeNormal();
        P.Thigh[i] = Joint(HipL+i);
        P.Knee[i] = Joint(KneeL+i);
        P.Ankle[i] = Joint(AnkleL+i);
        FRotator Shoe = (Joint(ToeL+i)-Joint(HeelL+i)).Rotation();
        Shoe.Pitch -= ShoePitch;
        P.Foot[i] = Shoe.Quaternion();
    }
    return P;
}

HumanPose ContinuousCapture::Take::Sample(double Seconds, Pose& Grip) const
{
    const double Cursor = FMath::Min(Seconds*SampleRate, double(Frames.Num()-1));
    const int32 A = FMath::Min(FMath::FloorToInt(Cursor), Frames.Num()-2);
    auto Read = [&](int32 FrameIndex, int32 Marker)
    {
        const auto& V = Frames[FrameIndex].Markers[Marker];
        return FVector(V[0], V[1], V[2])*.1 + FVector(BaselineX, 0, 0);
    };
    FVector Joints[MarkerCount];
    for (int32 Marker = 0; Marker < MarkerCount; ++Marker)
        Joints[Marker] = FMath::Lerp(Read(A, Marker), Read(A+1, Marker), Cursor-A);
    HumanPose Body = PoseFromJoints(Joints, ShoePitch);
    if (!Racket.IsEmpty())
    {
        auto Direction = [&](const int16* From, const int16* To)
        {
            return FMath::Lerp(FVector(From[0], From[1], From[2]), FVector(To[0], To[1], To[2]), Cursor-A).GetSafeNormal();
        };
        Grip.Axis = Direction(Racket[A].Shaft, Racket[A+1].Shaft);
        Grip.Face = Direction(Racket[A].Face, Racket[A+1].Face);
        HoldRecordedRacket(Body, Grip);
    }
    return Body;
}

HumanPose ContinuousCapture::BodyAt(double Seconds) const
{
    Pose Grip;
    return Takes[Selected].Sample(Seconds, Grip);
}

void ContinuousCapture::StartFilm(const FString& Folder, int32 Angle)
{
    FilmFolder = Folder;
    View = FMath::Clamp(Angle, 0, int32(UE_ARRAY_COUNT(Views))-1);
    ShowControls = false;
}

FRotator ContinuousCapture::Angle() const
{
    return Views[View].Rotation;
}

void ContinuousCapture::Draw(ACameraActor& Camera, UProceduralMeshComponent& Athlete) const
{
    const Take& Clip = Takes[Selected];
    Pose Grip;
    const HumanPose Body = Clip.Sample(Time, Grip);
    static thread_local Surface Skin;
    Skin.BeginFrame(!Athlete.GetNumSections());
    DrawSkin(Skin, Body, false);
    if (!Clip.Racket.IsEmpty()) DrawRacket(Skin, Grip);
    Skin.Apply(Athlete);

    const CaptureView& Angle = Views[View];
    Camera.GetCameraComponent()->SetFieldOfView(Angle.FieldOfView);
    Camera.SetActorLocationAndRotation(Angle.Position, Angle.Rotation);
}

void ContinuousCapture::Update(APlayerController& Controller, ACameraActor& Camera, UProceduralMeshComponent& Athlete, double Delta)
{
    if (!FilmFolder.IsEmpty())
    {
        // Hold the first pose while the renderer settles.
        constexpr int32 Settle = 45;
        Time = FMath::Max(0, FilmTick-Settle)/60.;
        if (Time > (Takes[Selected].Frames.Num()-1)/SampleRate)
        {
            FilmTick = 0;
            if (++Selected < Takes.Num()) return;
            Selected = Takes.Num()-1;
            UE_LOG(LogTemp, Display, TEXT("Capture film: %d takes"), Takes.Num());
            FilmFolder.Reset();
            FPlatformMisc::RequestExit(false);
            return;
        }
        Draw(Camera, Athlete);
        if (FilmTick >= Settle)
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FilmFolder/
                FString::Printf(TEXT("Take%02d/Frame%d.png"), Selected+1, FilmTick-Settle+1)), true, false);
        ++FilmTick;
        return;
    }
    if (CheckFrame>=0)
    {
        Time=(Takes[0].Frames.Num()-1)/SampleRate*CheckFrame/(CheckLength-1);
        View=CheckFrame>=100 ? 3 : 0;
        Draw(Camera, Athlete);
        return;
    }
    auto Pressed = [&](FKey Key, FKey Button)
    {
        return Controller.WasInputKeyJustPressed(Key) || Controller.WasInputKeyJustPressed(Button);
    };
    const int Change = int(Pressed(EKeys::Right, EKeys::Gamepad_DPad_Right))
                     - int(Pressed(EKeys::Left, EKeys::Gamepad_DPad_Left));
    if (!Compare) Selected = (Selected + Change + Takes.Num()) % Takes.Num();
    if ((!Compare && Change) || Pressed(EKeys::R, EKeys::Gamepad_FaceButton_Left)) Time = 0;
    if (Pressed(EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom)) Paused = !Paused;
    if (Pressed(EKeys::S, EKeys::Gamepad_FaceButton_Right)) Slow = !Slow;
    if (Pressed(EKeys::C, EKeys::Gamepad_FaceButton_Top)) View = (View+1) % UE_ARRAY_COUNT(Views);
    if (Pressed(EKeys::H, EKeys::Gamepad_Special_Right)) ShowControls = !ShowControls;
    const Take& Clip = Takes[Selected];
    const double Duration = Clip.Frames.Num()/SampleRate;
    const int StepFrames = int(Pressed(EKeys::Up, EKeys::Gamepad_DPad_Up))
                         - int(Pressed(EKeys::Down, EKeys::Gamepad_DPad_Down));
    if (Compare && Change) Time=FMath::Clamp(Time+Change*.5,0.,Duration-1./SampleRate);
    if (StepFrames)
    {
        Paused = true;
        Time = FMath::Clamp(Time + StepFrames/60., 0., Duration-1./SampleRate);
    }
    if (!Paused) Time = FMath::Fmod(Time + Delta*(Slow ? .5 : 1.), Duration);
    Draw(Camera, Athlete);
}

bool ContinuousCapture::Ball(FVector& Position) const
{
    const Take& Clip = Takes[Selected];
    if (!Clip.Ball.Num()) return false;
    const double Cursor = FMath::Min(Time*SampleRate, double(Clip.Frames.Num()-1));
    const int32 A = FMath::Min(FMath::FloorToInt(Cursor), Clip.Frames.Num()-2);
    auto Read = [&](int32 Index)
    {
        const int16* V = &Clip.Ball[3*Index];
        return FVector(V[0], V[1], V[2])*.1 + FVector(BaselineX, 0, 0);
    };
    // A negative height marks a ball that is out of play.
    if (Clip.Ball[3*A+2] < 0 || Clip.Ball[3*A+5] < 0) return false;
    Position = FMath::Lerp(Read(A), Read(A+1), Cursor-A);
    return true;
}

FString ContinuousCapture::Status() const
{
    const Take& Clip = Takes[Selected];
    return FString::Printf(TEXT("P%02d    /    %s    /    %s    /    %.2f of %.2f s"),
        Clip.Player, Compare && View==3 ? TEXT("Footwork") : Views[View].Name, Paused ? TEXT("Paused") : Slow ? TEXT("0.5x") : TEXT("1x"),
        Time, Clip.Frames.Num()/SampleRate);
}
}
