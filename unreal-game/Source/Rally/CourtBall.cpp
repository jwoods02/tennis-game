#include "CourtBall.h"
#include "Court.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
constexpr double Pause = .8;
const FVector Machine(1120, 0, 0);
const Tennis::FeedShot ForehandFeed{.Depth = 680, .Width = 70, .Pace = 2100};

// Flat drives reach the baseline at the captured waist-high contact. Keep the short and deep variations.
const Tennis::FeedShot Feeds[] = {
    {.Depth = 760, .Width = 150, .Pace = 2200, .Spin = 0},
    {.Depth = 760, .Width = -150, .Pace = 2200, .Spin = 0},
    {.Depth = 700, .Width = 290, .Pace = 2125, .Spin = 0},
    {.Depth = 700, .Width = -290, .Pace = 2125, .Spin = 0},
    {.Depth = 560, .Width = 60, .Pace = 1800},
    {.Depth = 960, .Width = -60, .Pace = 2100},
};

const TCHAR* Names[] = {TEXT("none"), TEXT("bounce"), TEXT("net"), TEXT("fence")};

Tennis::Ball Launch(const Tennis::FeedShot& Shot)
{
    return Tennis::Ball::Launch(FVector(Machine.X, Shot.From, Shot.Height), FVector(-Shot.Depth, Shot.Width, 0), Shot.Pace,
        Shot.Spin, Tennis::Conditions());
}
}

ACourtBall::ACourtBall()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Court"));
}

void ACourtBall::BeginPlay()
{
    Super::BeginPlay();
    const FLinearColor Felt(.72, 1, .014), Body(.02, .03, .05), Hopper(.25, .27, .3);
    Sphere = Court::Shape(*RootComponent, TEXT("Sphere"), FTransform::Identity, Felt);
    Sphere->SetVisibility(false);
    Court::Shape(*RootComponent, TEXT("Cube"), FTransform(FRotator::ZeroRotator, Machine + FVector(45, 0, 45), FVector(.6, .5, .9)), Body);
    Court::Shape(*RootComponent, TEXT("Cube"), FTransform(FRotator::ZeroRotator, Machine + FVector(45, 0, 102), FVector(.7, .6, .25)), Hopper);
    Court::Shape(*RootComponent, TEXT("Cylinder"), FTransform(FRotator(80, 0, 0), Machine + FVector(15, 0, 120), FVector(.1, .1, .4)), Body);
    bFeeding = !FParse::Param(FCommandLine::Get(), TEXT("NoFeed"));
    bForehandDrill = FParse::Param(FCommandLine::Get(), TEXT("ForehandDrill"));

    if (FParse::Param(FCommandLine::Get(), TEXT("BallCheck")))
    {
        Tennis::Ball Check = Launch(Tennis::FeedShot());
        while (!Check.Bounces) Check.Advance();
        UE_LOG(LogTemp, Display, TEXT("Rally: default feed first bounces at depth %.2f, width %.2f"), -Check.Bounce.X, Check.Bounce.Y);
    }
}

void ACourtBall::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Clock += DeltaSeconds;
    // A hitch skips time rather than replaying more than a tenth of a second at once.
    const int64 Due = FMath::RoundToInt64(Clock / Tennis::Step);
    Steps = FMath::Max(Steps, Due - 24);
    for (; Steps < Due; ++Steps) Advance();
    if (Sphere->IsVisible()) Show();
}

void ACourtBall::Play(const Tennis::Ball& Shot)
{
    Flight = Shot;
    bInPlay = true;
    Waiting = 0;
    Sphere->SetVisibility(true);
}

bool ACourtBall::FeedingSoon(double Seconds) const
{
    return bFeeding && !bInPlay && Waiting + Seconds >= Pause;
}

void ACourtBall::Feed()
{
    const Tennis::FeedShot& Shot = bForehandDrill ? ForehandFeed : Feeds[Next];
    UE_LOG(LogTemp, Display, TEXT("Rally: feed %d to depth %.0f, width %.0f at %.1f m/s"), Next, Shot.Depth, Shot.Width, Shot.Pace / 100);
    Play(Launch(Shot));
    if (!bForehandDrill) Next = (Next + 1) % UE_ARRAY_COUNT(Feeds);
}

void ACourtBall::Advance()
{
    if (!bInPlay && bFeeding && (Waiting += Tennis::Step) >= Pause) Feed();
    if (!Sphere->IsVisible()) return;
    const Tennis::Event Hit = Flight.Advance();
    if (Hit == Tennis::Event::None || !bInPlay) return;
    const FVector At = Hit == Tennis::Event::Bounce ? Flight.Bounce : Flight.P;
    UE_LOG(LogTemp, Display, TEXT("Rally: %s at %.1f, %.1f, %.1f, net clearance %.1f"), Names[int(Hit)], At.X, At.Y, At.Z,
        Flight.NetClearance);
    if (Hit == Tennis::Event::Bounce && Flight.Bounces < 2) return;
    bInPlay = false;
    Waiting = 0;
    if (!bForehandDrill) return;

    // The captured step carries the player forward. Reset between feeds at the current floor height.
    APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
    if (!Player) return;
    if (auto* Movement = Player->GetMovementComponent()) Movement->StopMovementImmediately();
    const FVector Ready(Court::Ready.X, Court::Ready.Y, Player->GetActorLocation().Z);
    Player->SetActorLocationAndRotation(Ready, FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
}

void ACourtBall::Show()
{
    const APlayerController* Player = GetWorld()->GetFirstPlayerController();
    const FVector Eye = Player && Player->PlayerCameraManager ? Player->PlayerCameraManager->GetCameraLocation() : Flight.P;
    // Drawn larger with distance so it stays readable from the match camera.
    const double Scale = FMath::Clamp(.00059 * FVector::Dist(Flight.P, Eye), 1.13, 2.18);
    FVector At = Flight.P;
    At.Z = FMath::Max(At.Z, Tennis::BallRadius * Scale);
    Sphere->SetWorldLocation(At);
    Sphere->SetWorldScale3D(FVector(Scale * Tennis::BallRadius / 50));
}
