#include "Stroke.h"
#include "Court.h"
#include "CourtBall.h"
#include "CourtGameMode.h"
#include "Racket.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "MotionWarpingComponent.h"
#include "RootMotionModifier_SkewWarp.h"

namespace
{
constexpr double Lead = .8, Follow = .7, BlendIn = .2, BlendOut = .3;
// A late swing plays faster up to this rate. Warping slides the root at most this far, and a hit needs the strings this near.
constexpr double Fastest = 1.5, Slide = 60, Near = 40, Tall = 60;
constexpr double Pace = 2300, Topspin = 45, Depth = Court::Baseline - 250, Width = Court::Sideline - 120;
const FName Slot(TEXT("DefaultSlot")), Marker(TEXT("Contact"));
const TCHAR* Sides[] = {TEXT("Forehand"), TEXT("Backhand")};
}

UStrokeComponent::UStrokeComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UStrokeComponent::BeginPlay()
{
    Super::BeginPlay();
    if (const auto* Mode = GetWorld()->GetAuthGameMode<ACourtGameMode>()) Ball = Mode->Ball;
    auto* Player = Cast<ACharacter>(GetOwner());
    if (!Ball || !Player) return;
    // Resolve against the same frame's socket after parallel pose evaluation.
    AddTickPrerequisiteComponent(Player->GetMesh());
    for (int32 Side = 0; Side < 2; ++Side)
    {
        // -Forehand= and -Backhand= try another clip without touching the project.
        FString Path = FString(TEXT("/Game/Tennis/Strokes/")) + Sides[Side];
        FParse::Value(FCommandLine::Get(), *(FString(Sides[Side]) + TEXT("=")), Path);
        if (Path == TEXT("None") || !FPackageName::DoesPackageExist(Path)) continue;
        Clips[Side] = LoadObject<UAnimSequence>(nullptr, *Path);
        if (!Clips[Side]) continue;
        for (const FAnimSyncMarker& Authored : Clips[Side]->AuthoredSyncMarkers)
            if (Authored.MarkerName == Marker) Contact[Side] = Authored.Time;
        if (Contact[Side] <= 0)
        {
            UE_LOG(LogTemp, Error, TEXT("Rally: %s has no Contact sync marker"), *Path);
            Clips[Side] = nullptr;
            continue;
        }
        FVector Strings, Travel;
        Reach(Side, Contact[Side] - LeadIn(Side), Strings, Travel);
        UE_LOG(LogTemp, Display, TEXT("Rally: %s %s, contact at %.2f s of %.2f, strings at %s, root travels %s"), Sides[Side],
            *Path, Contact[Side], Clips[Side]->GetPlayLength(), *Strings.ToCompactString(), *Travel.ToCompactString());
    }
}

// In the mesh's frame at the clip's first frame, with root motion left in.
FVector UStrokeComponent::Head(int32 Side, double Time, FTransform& Root) const
{
    const FReferenceSkeleton& Bones = Clips[Side]->GetSkeleton()->GetReferenceSkeleton();
    TArray<int32, TInlineAllocator<16>> Chain;
    for (int32 Bone = Bones.FindBoneIndex(Racket::Bone); Bone != INDEX_NONE; Bone = Bones.GetParentIndex(Bone)) Chain.Insert(Bone, 0);
    FTransform Hand = FTransform::Identity;
    for (const int32 Bone : Chain)
    {
        FTransform Local;
        Clips[Side]->GetBoneTransform(Local, FSkeletonPoseBoneIndex(Bone), FAnimExtractContext(Time), false);
        Hand = Local * Hand;
        if (Bone == Chain[0]) Root = Hand;
    }
    return Hand.TransformPosition(Racket::Strings);
}

void UStrokeComponent::Reach(int32 Side, double From, FVector& Strings, FVector& Travel) const
{
    FTransform Start, End;
    Head(Side, From, Start);
    const FVector At = Head(Side, Contact[Side], End);
    const FTransform Mesh = CastChecked<ACharacter>(GetOwner())->GetMesh()->GetRelativeTransform();
    Strings = Mesh.TransformPosition(Start.InverseTransformPosition(At));
    Travel = Mesh.TransformVector(Start.InverseTransformPosition(End.GetLocation()));
}

double UStrokeComponent::LeadIn(int32 Side) const
{
    return FMath::Min(Lead, Contact[Side]);
}

bool UStrokeComponent::Find(FPlan& Found) const
{
    if (!Ball->InPlay() || Ball->Live().V.X >= 0) return false;
    const FTransform Player = GetOwner()->GetActorTransform();
    double Closest = MAX_dbl;
    for (int32 Side = 0; Side < 2; ++Side)
    {
        if (!Clips[Side]) continue;
        FVector Strings, Travel;
        Reach(Side, Contact[Side] - LeadIn(Side), Strings, Travel);
        const FVector Meet = Player.TransformPosition(Strings);
        Tennis::Ball Flight = Ball->Live();
        double Time = 0;
        bool bDead = false;
        while (Flight.P.X > Meet.X && !bDead && Time < 3)
        {
            const Tennis::Event Hit = Flight.Advance();
            bDead = Hit == Tennis::Event::Net || Hit == Tennis::Event::Fence || Flight.Bounces > 1;
            Time += Tennis::Step;
        }
        const double Wide = FMath::Abs(Flight.P.Y - Meet.Y);
        if (bDead || Time >= 3 || Wide >= Closest) continue;
        Closest = Wide;
        Found = {Side, Time, Flight.P};
    }
    return Closest < MAX_dbl;
}

void UStrokeComponent::Begin()
{
    auto* Player = CastChecked<ACharacter>(GetOwner());
    UAnimInstance* Body = Player->GetMesh()->GetAnimInstance();
    if (!Body) return;
    const int32 Side = Plan.Side;
    const double Rate = FMath::Min(LeadIn(Side) / FMath::Max(Plan.Time, .01), Fastest);
    const double From = FMath::Max(0., Contact[Side] - Plan.Time * Rate);
    Playing = Body->PlaySlotAnimationAsDynamicMontage(Clips[Side], Slot, BlendIn, BlendOut, Rate, 1, -1, From);
    if (!Playing) return;

    FVector Strings, Travel;
    Reach(Side, From, Strings, Travel);
    const FTransform Start = Player->GetActorTransform();
    FVector Shift = Plan.Point - Start.TransformPosition(Strings);
    Shift.Z = 0;
    const double Gap = Shift.Size();
    Shift = Shift.GetClampedToMaxSize(Slide);
    if (auto* Warping = Player->FindComponentByClass<UMotionWarpingComponent>())
    {
        const FVector Feet = Start.TransformPosition(Travel) + Shift - FVector(0, 0, Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
        Warping->AddOrUpdateWarpTargetFromLocationAndRotation(Marker, Feet, Player->GetActorRotation());
        URootMotionModifier_SkewWarp::AddRootMotionModifierSkewWarp(Warping, Playing, From, Contact[Side], Marker,
            EWarpPointAnimProvider::None, FTransform::Identity, NAME_None, true, true, false);
    }
    ContactAt = Clock + Plan.Time;
    bResolved = false;
    UE_LOG(LogTemp, Display, TEXT("Rally: %s swing, contact in %.2f s at %s, rate %.2f from %.2f s, strings %.0f cm away, root slides %.0f"),
        Sides[Side], Plan.Time, *Plan.Point.ToCompactString(), Rate, From, Gap, Shift.Size());
}

void UStrokeComponent::Resolve()
{
    const auto* Player = CastChecked<ACharacter>(GetOwner());
    const FVector Off = Plan.Point - Player->GetMesh()->GetBoneTransform(Racket::Bone).TransformPosition(Racket::Strings);
    const bool bHit = Ball->InPlay() && Off.Size2D() <= Near && FMath::Abs(Off.Z) <= Tall;
    UE_LOG(LogTemp, Display, TEXT("Rally: %s, strings %.0f cm wide and %.0f cm high of the ball"), bHit ? TEXT("hit") : TEXT("miss"),
        Off.Size2D(), -Off.Z);
    if (!bHit) return;
    const auto* Controller = Cast<APlayerController>(Player->GetController());
    const double Aim = Controller ? Court::Stick(*Controller).Y : 0.;
    Ball->Play(Tennis::Ball::Launch(Plan.Point, FVector(Depth, Aim * Width, 0), Pace, Topspin, Tennis::Conditions()));
}

void UStrokeComponent::TickComponent(float DeltaTime, ELevelTick Type, FActorComponentTickFunction* Function)
{
    Super::TickComponent(DeltaTime, Type, Function);
    Clock += DeltaTime;
    if (!Ball) return;
    if (Playing)
    {
        UAnimInstance* Body = CastChecked<ACharacter>(GetOwner())->GetMesh()->GetAnimInstance();
        // Sample the frame nearest contact. A full frame late can put the racket past the ball.
        if (!bResolved && Clock + .5 * DeltaTime >= ContactAt)
        {
            bResolved = true;
            Resolve();
        }
        if (!Body || !Body->Montage_IsActive(Playing)) Playing = nullptr;
        else if (Body->Montage_GetPosition(Playing) >= Contact[Plan.Side] + Follow) Body->Montage_Stop(BlendOut, Playing);
    }
    else if (bWanted)
    {
        if (!Find(Plan)) bWanted = false;
        else if (Plan.Time <= LeadIn(Plan.Side))
        {
            bWanted = false;
            Begin();
        }
    }
}
