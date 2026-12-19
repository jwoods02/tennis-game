#include "BaselineGameMode.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"

namespace
{
const FLinearColor Ink(.006,.023,.034,.97), Lime(.73,1,.05), Paper(.95,.98,1), Mint(.18,1,.61);
const FLinearColor Soft(.50,.66,.72), Track(.052,.099,.122);

struct Panel
{
    UCanvas& Canvas;
    float Scale, X, Y;
    void Text(const FString& Line,float Left,float Top,float Size=14,FLinearColor Colour=Paper,bool Centre=false) const
    {
        auto Font=GEngine->GetMediumFont()->GetLegacySlateFontInfo();
        Font.Size=FMath::RoundToInt(Size*Scale);
        FCanvasTextItem Item(FVector2D(FMath::RoundToInt(X+Left*Scale),FMath::RoundToInt(Y+Top*Scale)),FText::FromString(Line),Font,Colour);
        Item.bCentreX=Centre;
        Canvas.DrawItem(Item);
    }
};
}

void ABaselineHUD::DrawSettings(const ABaselineGameMode& Mode)
{
    using namespace Tennis;
    const float W=Canvas->ClipX,H=Canvas->ClipY,S=FMath::Min(W/1280,H/720);
    const float X=W*.5-382*S,Y=H*.5-270*S;
    auto Rect=[&](FLinearColor Colour,float L,float T,float Width,float Height)
    {
        DrawRect(Colour,X+L*S,Y+T*S,Width*S,Height*S);
    };
    const Panel P{*Canvas,S,X,Y};
    const auto& Settings=Mode.Game.Settings;
    ShotAssists Config=Settings.Help;
    const int Page=Mode.Page;
    DrawRect(FLinearColor(0,0,0,.35),0,0,W,H);
    Rect(Ink,0,0,764,540);
    Rect(Lime,0,0,5,52);
    P.Text(TEXT("PAUSED    /    GAMEPLAY"),24,16,17,Lime);
    P.Text(Config.Name(),418,18,14,Mint);
    P.Text(TEXT("LB  /  RB     or     Q  /  E"),556,18,13,Soft);
    const TCHAR* Pages[]={TEXT("Match"),TEXT("Controls"),TEXT("Flat"),TEXT("Topspin"),TEXT("Slice"),TEXT("Lob"),TEXT("Practice")};
    for (int I=0;I<7;++I)
    {
        const float Left=18+104*I;
        Rect(I==Page ? Lime : Track,Left,60,102,36);
        P.Text(Pages[I],Left+51,69,13,I==Page ? Ink : Paper,true);
    }
    FString Hint;
    for (int I=0;I<Mode.MenuRows();++I)
    {
        const float Top=113+39*I;
        const bool Selected=Mode.Selection==I;
        if (Selected)
        {
            Rect(Track,18,Top,726,37);
            Rect(Mint,18,Top,4,37);
        }
        FString Label,Value,Detail;
        if (Page==0)
        {
            if (!I)
            {
                Label=TEXT("Shot assists");
                Value=Config.Name();
                Detail=TEXT("Choose a preset or tune the controls and individual shots on the tabs above.");
            }
            else if (I==1)
            {
                Label=TEXT("CPU level");
                Value=Mode.Match.LevelName();
                Detail=TEXT("Club gives you more time to read and return the ball.");
            }
            else if (I<5)
            {
                const Setting Key=Setting(I-2);
                Label=Settings.Label(Key);
                Value=Settings.Value(Key);
                Detail=I==4 ? TEXT("Changes acceleration and stopping. Ball physics stay the same.") :
                    TEXT("Court and air apply from the next point. Retries keep the original ball.");
            }
            else
            {
                Label=I==5 ? TEXT("Custom slot") : I==6 ? TEXT("Save current settings") : TEXT("Load saved settings");
                Value=I==5 ? (Mode.Slot==1 ? TEXT("A") : TEXT("B")) : TEXT("A  /  Enter");
                Detail=TEXT("Slots store all controls and shot sliders. The latest setup also saves on resume.");
            }
        }
        else if (Page==6)
        {
            const TCHAR* Actions[]={TEXT("Play the same ball"),TEXT("Replay last inputs"),TEXT("Practice speed"),TEXT("Return to live rally")};
            const TCHAR* Keys[]={TEXT("R"),TEXT("T"),TEXT("F"),TEXT("Backspace")};
            const TCHAR* Hints[]={TEXT("Replay the last return or miss. Your live point stays paused."),
                TEXT("Repeat the same stick and button inputs with your current assists."),
                TEXT("Slow practice and input playback. Simulation steps stay at 240 Hz."),
                TEXT("Resume from the original score, positions and ball flight.")};
            Label=Actions[I];
            Value=I==2 ? (Mode.bSlow ? TEXT("0.25x") : TEXT("1x")) : Keys[I];
            Detail=Hints[I];
            if ((!I && !Mode.CanRetry()) || (I==1 && Mode.LastTake.Inputs.IsEmpty())) Value=TEXT("Play a ball first");
            if (I==3 && !Mode.bTrial) Value=TEXT("In live mode");
        }
        else
        {
            const auto A=Page==1 ? MovementOption(Config,I) : ShotOption(Config,Mode.PageStroke(),I);
            Label=A.Name;
            Value=A.Display();
            Detail=A.Hint;
            if (A.Max>1)
            {
                const float Fill=231.f*(A.Value-A.Min)/(A.Max-A.Min);
                Rect(FLinearColor(.14,.22,.24),337,Top+17,231,4);
                Rect(Selected ? Lime : Mint,337,Top+17,Fill,4);
                Rect(Paper,334+Fill,Top+12,6,14);
            }
        }
        P.Text(Label,34,Top+9,14,Selected ? Lime : Paper);
        P.Text(Value,596,Top+9,14,Selected ? Lime : Mint);
        if (Selected) Hint=Detail;
    }
    if (Page==6)
    {
        P.Text(TEXT("During play"),34,298,15,Lime);
        P.Text(TEXT("D-pad left    Retry ball         D-pad right    Replay inputs         R3    Speed"),34,332,14);
        P.Text(TEXT("View / Backspace    Leave practice         D-pad up / G    Guides"),34,367,14);
    }
    if (Page>=2 && Page<=5)
    {
        P.Text(TEXT("The ball and racket stay the same. Assistance adjusts your swing before impact."),34,385,13,Soft);
    }
    Rect(Track,18,439,726,42);
    P.Text(Mode.MenuNotice.IsEmpty() ? Hint : Mode.MenuNotice,34,451,13);
    P.Text(TEXT("D-pad / arrows   Change       A / Enter   Select       Menu / P   Resume"),24,500,14,Lime);
}

void ABaselineHUD::DrawReview(const ABaselineGameMode& Mode)
{
    const float W=Canvas->ClipX,H=Canvas->ClipY,S=FMath::Min(W/1280,H/720);
    if (Mode.bTrial)
    {
        DrawRect(Ink,W*.5-308*S,24*S,534*S,42*S);
        const Panel Keys{*Canvas,S,W*.5f-41*S,24*S};
        Keys.Text(TEXT("R  Retry     T  Replay     F  Speed     P  Tune     Backspace  Exit"),0,12,13,Paper,true);
    }
    const auto& Shot=Mode.Result;
    if (Shot.Outcome.IsEmpty()) return;
    auto Trace=[&](const TArray<FVector>& Points,FLinearColor Colour,int Stride)
    {
        for (int I=1;I<Points.Num();I+=Stride)
        {
            const auto A=Project(Points[I-1]),B=Project(Points[I]);
            DrawLine(A.X,A.Y,B.X,B.Y,Colour,2*S);
        }
    };
    Trace(Shot.Flight,Mint,1);
    Trace(Shot.Plan,Paper,2);
    const float Top=Mode.Game.Settings.Athletes ? (Mode.bGuides && !Mode.bReview ? 235 : 128) : Mode.bGuides ? 174 : 120;
    const Panel P{*Canvas,S,24*S,Top*S};
    const bool Compare=Mode.bTrial && !Mode.PriorResult.Outcome.IsEmpty();
    DrawRect(Ink,P.X,P.Y,344*S,(Shot.Hit ? Compare ? 260 : 227 : 118)*S);
    P.Text(Shot.Feedback,14,12,16,Lime);
    if (!Shot.Hit)
    {
        P.Text(TEXT("Missed return"),14,42,14);
        P.Text(TEXT("R   Try again      P   Adjust assists"),14,78,13,Mint);
        return;
    }
    P.Text(Shot.Summary(),14,40,14,Mint);
    P.Text(FString::Printf(TEXT("Gap   %.0f cm        Off centre   %.1f cm"),Shot.Gap,Shot.Offset),14,73,13);
    P.Text(FString::Printf(TEXT("Prepared   %.0f%%      Balance   %.0f%%"),Shot.Charge*100,Shot.Balance*100),14,98,13);
    P.Text(Mode.Game.Controlled ? FString(Mode.Game.Settings.Athletes && Mode.Game.Motion.Held<.153 ?
        TEXT("Tap for placement") : TEXT("Held through contact")) :
        FString::Printf(TEXT("Raw  %+.0f ms      Assisted  %+.0f ms"),Shot.Raw,Shot.Residual),14,123,13);
    P.Text(FString::Printf(TEXT("Net   %+.0f cm       Depth   %.2f m"),Shot.Net,Shot.Landing.X*.01),14,148,13);
    P.Text(TEXT("Intended  - - -"),14,187,13);
    P.Text(TEXT("Actual  ——"),173,187,13,Mint);
    if (Compare) P.Text(TEXT("Prior    ")+Mode.PriorResult.Summary(),14,222,13,Soft);
    if (Mode.bReview)
    {
        const auto& Racket=Mode.Game.Racket;
        const Panel Face{*Canvas,S,W-263*S,121*S};
        DrawRect(Ink,Face.X,Face.Y,239*S,235*S);
        Face.Text(TEXT("STRING CONTACT"),119,12,13,Lime,true);
        const float Unit=3.3f*S, X=Face.X+119*S, Y=Face.Y+86*S;
        const float A=Tennis::Racquet::InnerLong*Unit, B=Tennis::Racquet::InnerShort*Unit;
        for (int I=0;I<48;++I)
        {
            const float Angle=I*PI/24, Next=(I+1)*PI/24;
            DrawLine(X+A*FMath::Cos(Angle),Y+B*FMath::Sin(Angle),X+A*FMath::Cos(Next),Y+B*FMath::Sin(Next),Paper,S);
        }
        for (int I=-6;I<=6;++I)
        {
            const float T=I/7.f, Extent=FMath::Sqrt(1-T*T);
            DrawLine(X+A*T,Y-B*Extent,X+A*T,Y+B*Extent,Track,S);
            DrawLine(X-A*Extent,Y+B*T,X+A*Extent,Y+B*T,Track,S);
        }
        const FVector Local=Shot.Contact-Racket.Centre;
        const float DotX=X+Unit*(Local|Racket.Axis);
        const float DotY=Y-Unit*Mode.Game.Side*(Local|(Racket.Normal^Racket.Axis));
        const float Radius=Unit*Tennis::BallRadius;
        for (int I=-10;I<=10;++I)
        {
            const float T=I/10.f, Span=Radius*FMath::Sqrt(1-T*T);
            DrawLine(DotX-Span,DotY+T*Radius,DotX+Span,DotY+T*Radius,Lime,Radius*.14f);
        }
        Face.Text(FString::Printf(TEXT("%.0f cm high    Racket %.1f m/s"),Shot.Contact.Z,Racket.Velocity.Size()*.01),119,144,12,Paper,true);
        Face.Text(TEXT("INCOMING BALL"),119,178,12,Soft,true);
        Face.Text(FString::Printf(TEXT("%.0f km/h    %+.0f rpm"),Racket.IncomingPace,Racket.IncomingSpin),119,200,13,Mint,true);
        const auto Hit=Project(Shot.Contact),Feet=Project(Shot.Setup);
        DrawLine(Hit.X-7*S,Hit.Y,Hit.X+7*S,Hit.Y,Lime,2*S);
        DrawLine(Hit.X,Hit.Y-7*S,Hit.X,Hit.Y+7*S,Lime,2*S);
        DrawLine(Feet.X-7*S,Feet.Y,Feet.X+7*S,Feet.Y,Paper,2*S);
        DrawLine(Feet.X,Feet.Y-7*S,Feet.X,Feet.Y+7*S,Paper,2*S);
    }
}
