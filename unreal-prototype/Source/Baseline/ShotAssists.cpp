#include "ShotAssists.h"
#include "Misc/FileHelper.h"

namespace Tennis
{
ShotAssists ShotAssists::Profile(int Index)
{
    ShotAssists Config;
    Config.Preset=Index;
    if (Index==0)
    {
        Config.Recovery=45;
        Config.Preparation=100;
        Config.Commitment=180;
        Config.Aim=70;
        for (auto& Shot : Config.Shots)
        {
            Shot.Timing+=20;
            Shot.Centre+=3;
            Shot.Technique+=20;
            Shot.Reach=100;
            Shot.Margin=35;
        }
    }
    if (Index==2)
    {
        Config.Brake=25;
        Config.Automatic=0;
        Config.Commitment=340;
        Config.Aim=15;
        for (auto& Shot : Config.Shots) Shot={30,0,0,0,25,0};
    }
    return Config;
}

const TCHAR* ShotAssists::Name() const
{
    const TCHAR* Names[]={TEXT("Accessible"),TEXT("Balanced"),TEXT("Simulation"),TEXT("Custom")};
    return Names[Preset];
}

Adjustment MovementOption(ShotAssists& C,int Row)
{
    switch (Row)
    {
    case 0: return {TEXT("Hold to rally"),C.Automatic,0,1,1,TEXT(""),TEXT("Hold through contact for a compact swing. Release in green to attack.")};
    case 1: return {TEXT("Braking"),C.Brake,0,100,5,TEXT("%"),TEXT("Gather earlier when running past your ideal stance.")};
    case 2: return {TEXT("Forehand preference"),C.Forehand,0,100,5,TEXT("%"),TEXT("Favour a forehand when either side is reachable.")};
    case 3: return {TEXT("Contact preference"),C.Depth,-100,100,10,TEXT(""),TEXT("Negative favours the rise. Positive lets the ball drop. Zero follows your feet.")};
    case 4: return {TEXT("Recovery"),C.Recovery,0,100,5,TEXT("%"),TEXT("Move back towards centre after a shot. Stick input takes priority.")};
    case 5: return {TEXT("Early preparation"),C.Preparation,0,160,10,TEXT(" ms"),TEXT("Begin turning before the button press if the ball has been in view long enough.")};
    case 6: return {TEXT("Lock shot choice"),C.Commitment,160,400,20,TEXT(" ms"),TEXT("Time before contact when switching shot buttons stops working.")};
    default:return {TEXT("Aim smoothing"),C.Aim,0,100,5,TEXT("%"),TEXT("Filter small stick movements during preparation.")};
    }
}

Adjustment ShotOption(ShotAssists& C,Stroke Type,int Row)
{
    auto& S=C.Shots[int(Type)];
    const TCHAR* Techniques[]={TEXT("Topspin brush"),TEXT("Face stability"),TEXT("Slice face angle"),TEXT("Upward swing")};
    switch (Row)
    {
    case 0: return {TEXT("Footwork correction"),S.Steps,0,AdjustmentLimit,5,TEXT(" cm"),TEXT("Maximum adjustment from a standstill. Running carries your existing movement.")};
    case 1: return {TEXT("Release correction"),S.Timing,0,100,5,TEXT("%"),TEXT("Correct part of a mistimed swing, up to 80 ms. Watch the green band.")};
    case 2: return {TEXT("Racket centring"),S.Centre,0,12,1,TEXT(" cm"),TEXT("Adjust the hand towards the centre of the strings within available reach.")};
    case 3: return {Techniques[int(Type)],S.Technique,0,100,5,TEXT("%"),TEXT("Stabilise this stroke's swing path when rushed or off balance.")};
    case 4: return {TEXT("Emergency reach"),S.Reach,0,100,5,TEXT("%"),TEXT("Attempt a stretch or a cramped block near the limit of your reach.")};
    default:return {TEXT("Aim margin"),S.Margin,0,80,5,TEXT(" cm"),TEXT("Aim further inside the lines on wide or deep shots.")};
    }
}

void Adjustment::Change(int Direction) const { Value=FMath::Clamp(Value+Step*Direction,Min,Max); }
FString Adjustment::Display() const
{
    if (Max==1) return Value ? TEXT("On") : TEXT("Off");
    return FString::FromInt(Value)+Unit;
}

static FString AssistFile(int Slot)
{
    if (Slot==AthleteDefaults) return FPaths::ProjectSavedDir()/TEXT("AthleteAssists.txt");
    return FPaths::ProjectSavedDir()/FString::Printf(TEXT("ShotAssists%d.txt"),Slot);
}

static Adjustment Option(ShotAssists& C,int Index)
{
    if (Index<MovementRows) return MovementOption(C,Index);
    Index-=MovementRows;
    return ShotOption(C,Stroke(Index/ShotRows),Index%ShotRows);
}

FString ShotAssists::Encode() const
{
    ShotAssists Copy=*this;
    FString Data=FString::Printf(TEXT("v1 %d"),Preset);
    for (int I=0;I<MovementRows+4*ShotRows;++I) Data+=FString::Printf(TEXT(" %d"),Option(Copy,I).Value);
    return Data;
}

bool ShotAssists::Save(int Slot) const
{
    return FFileHelper::SaveStringToFile(Encode(),*AssistFile(Slot));
}

bool ShotAssists::Load(int Slot)
{
    FString Data;
    return FFileHelper::LoadFileToString(Data,*AssistFile(Slot)) && Decode(Data);
}

bool ShotAssists::Decode(const FString& Data)
{
    TArray<FString> Values;
    Data.ParseIntoArrayWS(Values);
    ShotAssists Copy;
    if (Values.Num()!=2+MovementRows+4*ShotRows || Values[0]!=TEXT("v1") ||
        !LexTryParseString(Copy.Preset,*Values[1]) || Copy.Preset<0 || Copy.Preset>3) return false;
    for (int I=2;I<Values.Num();++I)
    {
        const auto A=Option(Copy,I-2);
        if (!LexTryParseString(A.Value,*Values[I]) || A.Value<A.Min || A.Value>A.Max || (A.Value-A.Min)%A.Step) return false;
    }
    *this=Copy;
    return true;
}
}
