#include "BaselineGameMode.h"
#include "AthleteSurface.h"
#include "Camera/CameraActor.h"
#include "Engine/Texture2D.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"

namespace
{
void BuildBall(UProceduralMeshComponent& Mesh)
{
    Tennis::Surface Felt;
    constexpr int Rows=48, Columns=80;
    for (int Row=0;Row<=Rows;++Row)
    for (int Column=0;Column<Columns;++Column)
    {
        const double Latitude=PI*(double(Row)/Rows-.5);
        const double Longitude=2*PI*Column/Columns;
        const FVector N(FMath::Cos(Longitude)*FMath::Cos(Latitude),
            FMath::Sin(Longitude)*FMath::Cos(Latitude),FMath::Sin(Latitude));
        const double Groove=FMath::Abs(Latitude-.72*FMath::Cos(2*Longitude));
        const double Seam=1.-FMath::SmoothStep(.055,.125,Groove);
        const double Edge=1.-FMath::SmoothStep(.10,.19,Groove);
        const FLinearColor Green=FMath::Lerp(FLinearColor(.72,1.,.014),FLinearColor(.06,.18,.006),Edge);
        Felt.Colors.Add(FMath::Lerp(Green,FLinearColor::White,Seam).ToFColor(false));
        Felt.Vertices.Add(N*(Tennis::BallRadius-.045*Edge));
        Felt.Normals.Add(N);
        if (!Row) continue;
        const int I=Row*Columns+Column,J=Row*Columns+(Column+1)%Columns;
        Felt.Indices.Append({I-Columns,I,J-Columns,J-Columns,I,J});
    }
    Felt.Apply(Mesh);
}

UTexture2D* MakeShadow()
{
    constexpr int Size=48;
    TArray64<uint8> Bytes;
    for (int Row=0;Row<Size;++Row)
    for (int Column=0;Column<Size;++Column)
    {
        const float X=(Column+.5f)*2/Size-1, Y=(Row+.5f)*2/Size-1;
        const float Fade=1-FMath::SmoothStep(.12f,1.f,FMath::Sqrt(X*X+Y*Y));
        Bytes.Append({16,7,1,uint8(255*Fade)});
    }
    auto* Texture=UTexture2D::CreateTransient(Size,Size,PF_B8G8R8A8,NAME_None,Bytes);
    Texture->Filter=TF_Bilinear;
    Texture->UpdateResource();
    return Texture;
}
}

void ABaselineGameMode::DisplayBall(FVector Position)
{
    if (!CourtCamera) return;
    if (!BallMesh->GetNumSections()) BuildBall(*BallMesh);
    const double Distance=FVector::Dist(Position,CourtCamera->GetActorLocation());
    const double Scale=Game.Settings.Athletes ? FMath::Clamp(.00059*Distance,1.13,2.18) :
        1.+.54*FMath::SmoothStep(1650.,3650.,Distance);
    Position.Z=FMath::Max(Position.Z,Tennis::BallRadius*Scale);
    BallMesh->SetWorldTransform(FTransform(BallTurn,Position,FVector(Scale)));
    BallMesh->SetVisibility(true);
}

void ABaselineHUD::DrawShadow(FVector Position)
{
    if (!BallShadow) BallShadow=MakeShadow();
    FVector Eye;
    FRotator View;
    PlayerOwner->GetPlayerViewPoint(Eye,View);
    const FVector Foot(Position.X,Position.Y,0);
    const FVector Ground=Project(Foot);
    const float Height=FMath::Clamp(float(Position.Z-Tennis::BallRadius)/310.f,0.f,1.f);
    const FVector Radius=FRotationMatrix(View).GetUnitAxis(EAxis::Y)*(9.+6.*Height);
    const float Width=FMath::Max(15.f*Canvas->ClipX/1280,float(2*FVector::Dist2D(Ground,Project(Foot+Radius))));
    const float Depth=Width*FMath::Max(.3f,float(FMath::Abs((Eye-Foot).GetSafeNormal().Z)));
    DrawTexture(BallShadow,Ground.X-Width*.5f,Ground.Y-Depth*.5f,Width,Depth,0,0,1,1,
        FLinearColor(1,1,1,.87f-.44f*Height));
}
