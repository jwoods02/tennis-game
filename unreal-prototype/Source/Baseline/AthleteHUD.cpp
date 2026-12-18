#include "BaselineGameMode.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"

namespace
{
const FLinearColor Navy(.006,.019,.030,.93), White(.96,.99,1.), TennisBall(.77,.99,.096);
const FLinearColor Faint(.57,.72,.77), GreenZone(.16,.94,.6), Orange(1.,.52,.18);

FString GamePoint(const Tennis::Rally& Match,int Side)
{
    const int Value=Match.Points[Side], Rival=Match.Points[1-Side];
    if (Value>=3 && Rival>=3)
        return Value==Rival ? TEXT("40") : Value>Rival ? TEXT("AD") : TEXT("–");
    static const TCHAR* Counts[]={TEXT("0"),TEXT("15"),TEXT("30"),TEXT("40")};
    return Counts[FMath::Clamp(Value,0,3)];
}

const TCHAR* StrokeLabel(Tennis::Stroke Type)
{
    static const TCHAR* Labels[]={TEXT("Topspin"),TEXT("Flat"),TEXT("Slice"),TEXT("Lob")};
    return Labels[int(Type)];
}
}

void ABaselineHUD::DrawAthlete(const ABaselineGameMode& Mode)
{
    using namespace Tennis;
    if (Mode.bFrozen) { DrawSettings(Mode); return; }
    const auto& G=Mode.Game;
    const auto& Match=Mode.Match;
    if (Match.Restart>0 || (G.State==Phase::Feeding && G.FeedNumber>1))
    {
        const double Away=Match.Restart>0 ? Match.Restart : Match.Opponent.Swing;
        const double Duration=Match.Restart>0 ? .19 : .15;
        auto Curtain=Navy;
        Curtain.A=1.-FMath::SmoothStep(.024,Duration,Away);
        if (Curtain.A>0) DrawRect(Curtain,0,0,Canvas->ClipX,Canvas->ClipY);
    }
    if (Mode.bHideHUD) return;
    const auto& M=G.Motion;
    const float S=FMath::Min(Canvas->ClipX/1280.f,Canvas->ClipY/720.f);
    const float W=Canvas->ClipX/S,H=Canvas->ClipY/S,X=W*.5f;
    const bool Live=Match.Started, Demo=Mode.Demonstration(), Incoming=G.State==Phase::Incoming;
    const bool Guides=Mode.bGuides;
    auto Text=[&](const FString& Line,float Left,float Top,int Size,FLinearColor Color=White,bool Centre=false)
    {
        auto Font=GEngine->GetMediumFont()->GetLegacySlateFontInfo();
        Font.Size=FMath::RoundToInt(Size*S);
        FCanvasTextItem Item(FVector2D(FMath::RoundToInt(Left*S),FMath::RoundToInt(Top*S)),FText::FromString(Line),Font,Color);
        Item.bCentreX=Centre;
        Canvas->DrawItem(Item);
    };
    auto Rect=[&](float Left,float Top,float Width,float Height,FLinearColor Colour=Navy)
    {
        DrawRect(Colour,Left*S,Top*S,Width*S,Height*S);
    };
    auto Ring=[&](FVector Position,double Radius,FLinearColor Paint,bool Dashed)
    {
        auto Arc=[&](int I)
        {
            const double T=I*PI/24.;
            return Project(Position+FVector(FMath::Cos(T),FMath::Sin(T),0)*Radius);
        };
        for (int I=0;I<48;I+=Dashed ? 4 : 2)
        {
            const auto A=Arc(I),B=Arc(I+2);
            DrawLine(A.X,A.Y,B.X,B.Y,Paint,1.75*S);
        }
    };

    if (Live)
    {
        Rect(24,24,192,68);
        for (int I=0;I<2;++I)
        {
            const float Top=24+I*34;
            const FLinearColor Kit=I ? FLinearColor(1,.27,.17) : FLinearColor(.10,.65,1.);
            Rect(24,Top,4,34,Kit);
            Text(I ? TEXT("CPU") : TEXT("YOU"),41,Top+7,13);
            Text(FString::FromInt(Match.Games[I]),139,Top+6,14,Faint,true);
            Rect(161,Top,55,34,I==int(Match.FarReceiving) ? TennisBall : FLinearColor(.04,.088,.112));
            Text(GamePoint(Match,I),188,Top+5,15,I==int(Match.FarReceiving) ? Navy : White,true);
        }
        Rect(29,57,131,1,FLinearColor(.06,.11,.13));
        Rect(24,93,192,26);
        Text(Match.LevelName(),36,98,11,Faint);
        Text(FString::Printf(TEXT("Rally %d"),Match.Hits),174,98,11,Faint,true);
    }
    else
    {
        Rect(24,24,225,61);
        Rect(24,24,4,61,TennisBall);
        Text(TEXT("BASELINE"),42,32,16);
        Text(TEXT("ATHLETE"),165,38,10,TennisBall);
        Text(TEXT("Warm-up   /   California"),42,59,11,Faint);
        Rect(W-270,24,246,61);
        Text(TEXT("WASD  /  Left stick"),W-253,34,13);
        Text(TEXT("Move, brake and change direction"),W-253,57,10,Faint);
        Rect(X-305,H-101,610,77);
        Rect(X-305,H-101,610,3,TennisBall);
        Text(TEXT("Enter  /  A     Start rally"),X,H-89,16,TennisBall,true);
        Text(TEXT("Space / A   Flat        B   Topspin        X   Slice        Y   Lob"),X,H-57,12,White,true);
    }

    if (G.Time<Mode.MarkUntil) Text(TEXT("Marked"),X,30,14,TennisBall,true);
    if (Mode.bTrial || (Guides && G.State==Phase::Outgoing)) DrawReview(Mode);
    if (Mode.bReview) return;
    if (Guides)
    {
        Rect(24,132,226,93);
        Text(FString::Printf(TEXT("%s    %.1f m/s"),Name(M.Action),G.Velocity.Size2D()*.01),37,141,13,TennisBall);
        Text(FString::Printf(TEXT("Balance %.0f%%    Load %.0f%%"),G.Balance*100,M.Load*100),37,167,11);
        const TCHAR* Contact[]={TEXT("In flight"),TEXT("Left foot"),TEXT("Right foot"),TEXT("Both feet")};
        Text(Contact[M.Support],37,191,11,Faint);
        if (Incoming && G.HitFrame && G.ContactIn()>0)
        {
            Ring(G.Setup,26,GreenZone,true);
            for (int I=G.Frame;I<G.HitFrame;I+=10)
            {
                const auto P=Project(G.Path[I]);
                DrawRect(White,P.X,P.Y,3*S,3*S);
            }
        }
    }
    if (Live && !Mode.bTrial && Match.Hits && G.State!=Phase::Result)
    {
        const auto& Last=Match.FarReceiving ? G : Match.Opponent;
        Rect(W-222,24,198,43);
        Text(StrokeLabel(Last.Return),W-207,37,12,Faint);
        Text(FString::Printf(TEXT("%.0f km/h"),Last.Pace),W-79,34,15,White,true);
    }
    if (!Demo && !Mode.bTrial)
    {
        Rect(24,H-53,Live ? 284 : 247,29);
        Text(Live ? TEXT("R  Retry      T  Replay      G  Guides      P  Help") :
            TEXT("G  Guides      P  Assists      C  Camera"),36,H-46,10,Faint);
    }
    if (!Live) return;
    if (G.State==Phase::Result)
    {
        Rect(X-188,H-83,376,51);
        Text(G.Feedback,X,H-70,16,TennisBall,true);
        return;
    }
    if (Demo && !Guides) return;
    if (Incoming && G.FirstBounce && G.Frame<G.FirstBounce)
        Ring(G.Path[G.FirstBounce],21,FLinearColor(1.,1.,1.,.76),true);
    if (G.Holding || (G.Committed && G.Controlled && G.ContactIn()>.19))
        Ring(G.Target(),34,TennisBall,false);
    const bool Aiming=Incoming && G.HitFrame && G.ContactIn()>0;
    const bool JustHit=G.State==Phase::Outgoing && M.PhaseTime(G)<.59;
    if (!Aiming && !JustHit) return;
    const TCHAR* Wing=G.Side>0 ? TEXT("Forehand") : TEXT("Backhand");
    const float Y=H-83;
    Rect(X-188,Y,376,58);
    if (JustHit)
    {
        Text(FString::Printf(TEXT("%s   ·   %s"),Wing,*G.Feedback),X,Y+7,14,G.InGreen() ? GreenZone : Orange,true);
        Text(FString::Printf(TEXT("%.0f km/h     Recover"),G.Pace),X,Y+33,11,Faint,true);
    }
    else if (G.Holding || G.Committed)
    {
        const FString Style=G.Controlled ? TEXT("Control") : G.Committed ? TEXT("Swing") :
            FString::Printf(TEXT("%.0f%% power"),100.*G.Charge);
        Text(FString::Printf(TEXT("%s   ·   %s   ·   %s"),Wing,StrokeLabel(G.Return),*Style),X,Y+6,12,White,true);
        if (!G.Holding)
        {
            const double Ms=G.Error*1000;
            const FString Cue=G.Controlled ? TEXT("Placement") : FMath::Abs(Ms)<20 ? TEXT("On time") :
                FString::Printf(TEXT("%.0f ms %s"),FMath::Abs(Ms),Ms<0. ? TEXT("early") : TEXT("late"));
            Text(Cue,X,Y+32,11,G.InGreen() ? GreenZone : Orange,true);
            return;
        }
        Text(TEXT("Release"),X-171,Y+32,11,Faint);
        const float Mark=X+67,Width=G.GreenTime()*326;
        Rect(X-95,Y+39,266,3,FLinearColor(.25,.35,.38));
        Rect(Mark-Width,Y+35,Width*2,11,GreenZone);
        Rect(Mark+FMath::Clamp(G.ReleaseMark()*326.,-162.,104.)-2,Y+30,4,21,TennisBall);
        Rect(X-188,Y+56,376*G.Charge,2,TennisBall);
    }
    else
    {
        const auto Gap=G.Setup-G.Player;
        const bool StepIn=Gap.Size2D()>G.Help().Steps+18.;
        const TCHAR* Move=FMath::Abs(Gap.X)>FMath::Abs(Gap.Y) ? (Gap.X>0 ? TEXT("Step in") : TEXT("Move back")) :
            (Gap.Y>0 ? TEXT("Move right") : TEXT("Move left"));
        Text(FString::Printf(TEXT("%s   ·   %s"),Wing,StepIn ? Move : TEXT("Tap for control or hold for power")),
            X,Y+7,12,StepIn ? Orange : White,true);
        Text(TEXT("Space / A   Flat     B   Topspin     X   Slice     Y   Lob"),X,Y+33,10,Faint,true);
    }
}
