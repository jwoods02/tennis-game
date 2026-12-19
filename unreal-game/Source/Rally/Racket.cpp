#include "Racket.h"
#include "Court.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"

namespace
{
// The grip in the weapon bone's frame, where the fingers point along -X, +Z runs from little finger to index and the palm faces +Y.
// Given as the shaft's direction, the string face's normal and the palm point the handle passes through.
// The handle crosses the palm about 65 degrees from the fingers, as in an eastern grip. Scripts/tennis_index.py copies Racket::Strings.
const FTransform Grip(FRotationMatrix::MakeFromXZ(FVector(-.42, 0, .91), FVector(0, 1, 0)).ToQuat(), FVector(-6.5, .5, .4));

constexpr double Length = 68.5, ButtToPalm = 5, BeamRadius = .88;
constexpr double InnerLong = 16, InnerShort = 645 / (PI * InnerLong);
constexpr double PalmToCentre = Length - ButtToPalm - InnerLong - 2 * BeamRadius;

// Places the engine's 100 cm cylinder between two points.
FTransform Rod(const FVector& From, const FVector& To, double Radius)
{
    return FTransform(FQuat::FindBetweenNormals(FVector::UpVector, (To - From).GetSafeNormal()), (From + To) / 2,
        FVector(Radius / 50, Radius / 50, FVector::Dist(From, To) / 100));
}
}

const FName Racket::Bone(TEXT("weapon_r"));
const FVector Racket::Strings = Grip.TransformPosition(FVector(PalmToCentre, 0, 0));
const FVector Racket::SupportGrip = Grip.TransformPosition(FVector(9, 0, 0));

UStaticMeshComponent* Racket::Hold(AActor& Player)
{
    TInlineComponentArray<USkeletalMeshComponent*> Meshes(&Player);
    USkeletalMeshComponent* const* Hand =
        Meshes.FindByPredicate([](const USkeletalMeshComponent* Mesh) { return Mesh->GetBoneIndex(Bone) != INDEX_NONE; });
    if (!Hand) return nullptr;

    auto* Racket = NewObject<UStaticMeshComponent>(&Player);
    Racket->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Racket->SetupAttachment(*Hand, Bone);
    Racket->SetRelativeTransform(Grip);
    Racket->RegisterComponent();

    // A placeholder in engine shapes, until a modelled racket goes on with Racket->SetStaticMesh in their place.
    const FLinearColor Gut = FLinearColor::FromSRGBColor(FColor(0xb1, 0xbf, 0xc5));
    const FLinearColor Handle = FLinearColor::FromSRGBColor(FColor(0xe9, 0xea, 0xea));
    const FLinearColor Frame = FLinearColor::FromSRGBColor(FColor(0x16, 0x22, 0x33));
    const FVector Head(PalmToCentre, 0, 0);
    Court::Shape(*Racket, TEXT("Cylinder"), Rod(FVector(-ButtToPalm, 0, 0), FVector(14, 0, 0), 1.76), Handle);
    Court::Shape(*Racket, TEXT("Cylinder"), Rod(FVector(14, 0, 0), FVector(17, 0, 0), 1.36), Frame);
    for (const double Side : {-1., 1.})
        Court::Shape(*Racket, TEXT("Cylinder"), Rod(FVector(17, 0, 0), Head + FVector(-14.5, 7 * Side, 0), BeamRadius), Frame);
    Court::Shape(*Racket, TEXT("Cylinder"),
        FTransform(FQuat::Identity, Head, FVector(InnerLong + 2 * BeamRadius, InnerShort + 2 * BeamRadius, BeamRadius) / 50), Frame);
    Court::Shape(*Racket, TEXT("Cylinder"), FTransform(FQuat::Identity, Head, FVector(InnerLong / 50, InnerShort / 50, BeamRadius * 1.1 / 50)),
        Gut);
    return Racket;
}
