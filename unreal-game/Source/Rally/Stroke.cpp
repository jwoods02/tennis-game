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
#include "Misc/ConfigCacheIni.h"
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

void TracePose(const ACharacter& Player, const FVector& Ball, double Time)
{
    const auto* Mesh = Player.GetMesh();
    const auto* Body = Mesh->GetAnimInstance();
    const FVector Line = Mesh->GetBoneLocation(TEXT("upperarm_r")) - Mesh->GetBoneLocation(TEXT("upperarm_l"));
    UE_LOG(LogTemp, Log, TEXT("StrokePose: %.4f,%.3f,%.2f,%s,%s,%s,%s,%s,%s,%s,%s,%s"), Time,
        Body ? Body->GetSlotMontageLocalWeight(Slot) : 0., FMath::RadiansToDegrees(FMath::Atan2(-Line.X, Line.Y)),
        *Mesh->GetBoneLocation(TEXT("root")).ToString(), *Mesh->GetBoneLocation(TEXT("pelvis")).ToString(),
        *Mesh->GetBoneLocation(TEXT("foot_l")).ToString(), *Mesh->GetBoneLocation(TEXT("foot_r")).ToString(),
        *Mesh->GetBoneLocation(TEXT("ball_l")).ToString(), *Mesh->GetBoneLocation(TEXT("ball_r")).ToString(),
        *Mesh->GetBoneTransform(Racket::Bone).TransformPosition(Racket::Strings).ToString(),
        *Ball.ToString(), *Player.GetActorLocation().ToString());
}
}

UStrokeComponent::UStrokeComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UStrokeComponent::BeginPlay()
{
    Super::BeginPlay();
    auto* Player = Cast<ACharacter>(GetOwner());
    if (!Player || !Player->GetMesh()) return;
    if (const auto* Mode = GetWorld()->GetAuthGameMode<ACourtGameMode>()) Ball = Mode->Ball;
    if (!Ball) return;
    // Resolve against the same frame's socket after parallel pose evaluation.
    AddTickPrerequisiteComponent(Player->GetMesh());
    if (FParse::Param(FCommandLine::Get(), TEXT("Footwork")))
    {
        const TCHAR* Names[] = {TEXT("Ready"), TEXT("Split"), TEXT("Left"), TEXT("Right")};
        static_assert(UE_ARRAY_COUNT(Names) == StepCount);
        for (const TCHAR* Name : Names)
        {
            FString Path;
            GConfig->GetString(TEXT("Tennis.FootworkStudy"), Name, Path, GGameIni);
            auto* Clip = LoadObject<UAnimSequence>(nullptr, *Path);
            if (!Clip || Clip->HasRootMotion())
            {
                UE_LOG(LogTemp, Error, TEXT("Rally: expected in-place movement %s"), *Path);
                Steps.Reset();
                break;
            }
            Steps.Add(Clip);
        }
    }
    for (int32 Side = 0; Side < 2; ++Side)
    {
        // -Forehand= and -Backhand= try another clip without touching the project.
        FString Path;
        GConfig->GetString(TEXT("Tennis.Strokes"), Sides[Side], Path, GGameIni);
        FParse::Value(FCommandLine::Get(), *(FString(Sides[Side]) + TEXT("=")), Path);
        if (Path == TEXT("None")) continue;
        if (Path.IsEmpty() || !FPackageName::DoesPackageExist(Path))
        {
            UE_LOG(LogTemp, Warning, TEXT("Rally: missing %s animation: %s"), Sides[Side], *Path);
            continue;
        }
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

void UStrokeComponent::Begin(double DeltaTime)
{
    auto* Player = CastChecked<ACharacter>(GetOwner());
    UAnimInstance* Body = Player->GetMesh()->GetAnimInstance();
    if (!Body) return;
    const int32 Side = Plan.Side;
    // Half a frame between evaluated poses can put a drive 20 cm past the incoming ball.
    if (DeltaTime > 0 && Plan.Time >= DeltaTime)
        Plan.Time = FMath::RoundToDouble(Plan.Time / DeltaTime) * DeltaTime;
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
    const FTransform Hand = Player->GetMesh()->GetBoneTransform(Racket::Bone);
    const FVector Centre = Hand.TransformPosition(Racket::Strings);
    const FVector Off = Plan.Point - Centre;
    const bool bHit = Ball->InPlay() && Off.Size2D() <= Near && FMath::Abs(Off.Z) <= Tall;
    const FVector Live = Ball->Live().P - Centre;
    if (Plan.Side == 1 && FParse::Param(FCommandLine::Get(), TEXT("StrokeTrace")))
    {
        const FVector Palm = Player->GetMesh()->GetBoneTransform(TEXT("weapon_l")).TransformPosition(FVector(6.5, -.5, -.4));
        const FVector Grip = Hand.TransformPosition(Racket::SupportGrip);
        UE_LOG(LogTemp, Log, TEXT("Backhand: support palm %.2f cm from grip at decision"), FVector::Dist(Palm, Grip));
    }
    UE_LOG(LogTemp, Display, TEXT("Rally: %s, strings %.1f cm horizontally and %+.1f cm vertically from plan; ")
        TEXT("live ball %.1f cm from centre, %+.1f cm off face"),
        bHit ? TEXT("hit") : TEXT("miss"), Off.Size2D(), -Off.Z, Live.Size(), Live | Hand.GetUnitAxis(EAxis::Y));
    if (!bHit) return;
    const auto* Controller = Cast<APlayerController>(Player->GetController());
    const double Aim = Controller ? Court::Stick(*Controller).Y : 0.;
    Ball->Play(Tennis::Ball::Launch(Plan.Point, FVector(Depth, Aim * Width, 0), Pace, Topspin, Tennis::Conditions()));
}

void UStrokeComponent::MoveFeet(bool bRecovering)
{
    auto* Player = CastChecked<ACharacter>(GetOwner());
    auto* Body = Player->GetMesh()->GetAnimInstance();
    if (!Body) return;
    if (Footwork && !Body->Montage_IsActive(Footwork)) Footwork = nullptr;

    // On the first blend-out frame the velocity still comes from the stroke's root motion.
    const FVector Velocity = bRecovering ? FVector::ZeroVector : Player->GetVelocity();
    const double Speed = FMath::Abs(Velocity.Y);
    if (FMath::Abs(Velocity.X) > 20 || Speed > 360 || Player->GetActorForwardVector().X < .96)
    {
        if (Footwork) Body->Montage_Stop(.15f, Footwork);
        Footwork = nullptr;
        return;
    }

    EStep Next = Ready;
    if (Speed > 10) Next = Velocity.Y < 0 ? Left : Right;
    else if (Footwork && Step == Split) return;
    else if (Ball->FeedingSoon(.17)) Next = Split;

    const bool bShuffle = Next == Left || Next == Right;
    const float Rate = bShuffle ? FMath::Max(.1, Speed / 350.) : 1.;
    if (Footwork && Step == Next)
    {
        if (bShuffle) Body->Montage_SetPlayRate(Footwork, Rate);
        return;
    }

    Step = Next;
    const float Blend = bRecovering ? BlendOut : Next == Split ? .08f : .14f;
    Footwork = Body->PlaySlotAnimationAsDynamicMontage(Steps[Next], Slot, Blend, .12f, Rate, Next == Split ? 1 : 100);
    if (Footwork) UE_LOG(LogTemp, Display, TEXT("Rally: footwork %s"), *Steps[Next]->GetPathName());
}

void UStrokeComponent::TickComponent(float DeltaTime, ELevelTick Type, FActorComponentTickFunction* Function)
{
    Super::TickComponent(DeltaTime, Type, Function);
    Clock += DeltaTime;
    if (!Ball) return;
    static const bool bTracePose = FParse::Param(FCommandLine::Get(), TEXT("StrokeTrace"));
    if (bTracePose) TracePose(*CastChecked<ACharacter>(GetOwner()), Ball->Live().P, Clock);
    const bool bWasSwinging = Playing != nullptr;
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
            Begin(DeltaTime);
        }
    }
    if (!Playing && !Steps.IsEmpty()) MoveFeet(bWasSwinging);
}
