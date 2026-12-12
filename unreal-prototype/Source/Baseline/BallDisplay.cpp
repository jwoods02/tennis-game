#include "BaselineGameMode.h"
#include "Engine/Texture2D.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"

namespace
{
constexpr int Size=32;
constexpr float TexelRadius=13.f;
UTexture2D* BallTexture(bool Shadow)
{
    TArray64<uint8> Bytes;
    Bytes.Reserve(Size*Size*4);
    FRandomStream Noise(17);
    for (int Row=0;Row<Size;++Row)
    for (int Column=0;Column<Size;++Column)
    {
        const float X=(Column+.5f-Size*.5f)/TexelRadius;
        const float Y=(Row+.5f-Size*.5f)/TexelRadius;
        const float R=FMath::Sqrt(X*X+Y*Y);
        FLinearColor Color(.001f,.006f,.018f);
        if (Shadow)
            Color.A=1-FMath::SmoothStep(.05f,1.2f,R);
        else
        {
            const float Z=FMath::Sqrt(FMath::Max(0.f,1-X*X-Y*Y));
            const float U=.866f*X-.5f*Y, V=.5f*X+.866f*Y;
            const float Groove=FMath::Abs(FMath::Abs(U)-.38f-.60f*V*V);
            const float Seam=1-FMath::SmoothStep(.047f,.13f,Groove);
            const float Light=FMath::Clamp(.77f*Z-.42f*X-.48f*Y,0.f,1.f);
            const float Grain=Noise.FRandRange(-.046f,.046f);
            const FLinearColor Green=FMath::Lerp(FLinearColor(.18f,.33f,.008f),
                FLinearColor(.91f,1.f,.048f),Light);
            Color=FMath::Lerp(Green,FLinearColor::White*(.56f+.44f*Light),Seam)*(1+Grain);
            Color.A=1-FMath::SmoothStep(.88f,1.10f,R+Grain*.65f);
        }
        const FColor Pixel=Color.ToFColor(true);
        Bytes.Append(reinterpret_cast<const uint8*>(&Pixel),sizeof(Pixel));
    }
    auto* Texture=UTexture2D::CreateTransient(Size,Size,PF_B8G8R8A8,NAME_None,Bytes);
    Texture->Filter=TF_Bilinear;
    Texture->SRGB=true;
    Texture->UpdateResource();
    return Texture;
}
}

void AControllerCheckHUD::DrawBall(FVector Position)
{
    if (!Felt)
    {
        Felt=BallTexture(false);
        BallShadow=BallTexture(true);
    }
    const FVector Center=Project(Position);
    FVector Eye;
    FRotator View;
    PlayerOwner->GetPlayerViewPoint(Eye,View);
    const FVector Radius=FRotationMatrix(View).GetUnitAxis(EAxis::Y)*Tennis::BallRadius;
    const FVector Foot(Position.X,Position.Y,0);
    const FVector Ground=Project(Foot);
    const float Height=FMath::Clamp(float(Position.Z-Tennis::BallRadius)/215.f,0.f,1.f);
    // The transparent border of the felt texture isn't part of the ball.
    const float Projected=2.f*FVector::Dist2D(Center,Project(Position+Radius));
    const float Visibility=5.5f*FMath::Min(Canvas->ClipX/1920.f,Canvas->ClipY/1080.f);
    const float Visible=FMath::Sqrt(Projected*Projected+Visibility*Visibility);
    const float Diameter=Visible*Size/(2.f*TexelRadius);
    const float Width=FVector::Dist2D(Ground,Project(Foot+Radius))*Size/TexelRadius*(1.18f+.74f*Height);
    const float Depth=Width*FMath::Abs((Eye-Foot).GetSafeNormal().Z);
    DrawTexture(BallShadow,Ground.X-Width*.5f,Ground.Y-Depth*.5f,Width,Depth,0,0,1,1,
        FLinearColor(1,1,1,.68f-.41f*Height));
    DrawTexture(Felt,Center.X-Diameter*.5f,Center.Y-Diameter*.5f,Diameter,Diameter,0,0,1,1);
}
