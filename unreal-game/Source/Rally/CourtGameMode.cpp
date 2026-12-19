#include "CourtGameMode.h"
#include "Court.h"
#include "CourtBall.h"
#include "CourtController.h"
#include "StandInCharacter.h"
#include "Components/BoxComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"

namespace
{
const TCHAR* SampleCharacter = TEXT("/Game/Blueprints/SandboxCharacter_CMC");
}

ACourtGameMode::ACourtGameMode()
{
    PlayerControllerClass = ACourtController::StaticClass();
    DefaultPawnClass = AStandInCharacter::StaticClass();
}

void ACourtGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);

    FString Package;
    if (!FParse::Value(FCommandLine::Get(), TEXT("Pawn="), Package) && FPackageName::DoesPackageExist(SampleCharacter))
        Package = SampleCharacter;
    if (!Package.IsEmpty() && Package != TEXT("StandIn"))
    {
        const FString Class = Package + TEXT(".") + FPackageName::GetShortName(Package) + TEXT("_C");
        if (UClass* Pawn = LoadClass<APawn>(nullptr, *Class)) DefaultPawnClass = Pawn;
        else UE_LOG(LogTemp, Error, TEXT("Rally: cannot load pawn %s"), *Class);
    }
    UE_LOG(LogTemp, Display, TEXT("Rally: pawn %s"), *GetNameSafe(DefaultPawnClass));

    // The court mesh was imported without collision, so the ground, net and fences are blocked here.
    AActor* Bounds = GetWorld()->SpawnActor<AActor>();
    const auto Block = [Bounds](const FVector& Centre, const FVector& Extent)
    {
        auto* Box = NewObject<UBoxComponent>(Bounds);
        Box->SetBoxExtent(Extent);
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        if (Bounds->GetRootComponent()) Box->SetupAttachment(Bounds->GetRootComponent());
        else Bounds->SetRootComponent(Box);
        Box->RegisterComponent();
        Box->SetWorldLocation(Centre);
    };
    constexpr double Wall = 50, Height = 300;
    Block(FVector(0, 0, -Wall), FVector(Court::BackFence + 2 * Wall, Court::SideFence + 2 * Wall, Wall));
    Block(FVector(0, 0, Height), FVector(Wall, Court::SideFence, Height));
    for (const double Side : {-1., 1.})
    {
        Block(FVector(Side * (Court::BackLimit + Wall), 0, Height), FVector(Wall, Court::SideFence, Height));
        Block(FVector(0, Side * (Court::SideFence + Wall), Height), FVector(Court::BackFence, Wall, Height));
    }
    Ball = GetWorld()->SpawnActor<ACourtBall>();
}

void ACourtGameMode::RestartPlayer(AController* NewPlayer)
{
    RestartPlayerAtTransform(NewPlayer, FTransform(Court::Ready));
}
