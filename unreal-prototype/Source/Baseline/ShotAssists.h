#pragma once

#include "CoreMinimal.h"

namespace Tennis
{
enum class Stroke { Topspin, Flat, Slice, Lob };

constexpr int AdjustmentLimit=125, AthleteDefaults=-1;

struct StrokeHelp
{
    int Steps=AdjustmentLimit, Timing=50, Centre=5, Technique=60, Reach=80, Margin=0;
};

struct ShotAssists
{
    int Preset=1, Brake=100, Forehand=0, Depth=0, Recovery=0, Preparation=0, Commitment=260, Aim=50, Automatic=1;
    StrokeHelp Shots[4]={{},{AdjustmentLimit,35,4,40,70,0},{AdjustmentLimit,65,6,70,90,0},{AdjustmentLimit,50,5,55,80,0}};

    static ShotAssists Profile(int Index);
    const TCHAR* Name() const;
    FString Encode() const;
    bool Decode(const FString& Data);
    bool Save(int Slot) const;
    bool Load(int Slot);
};

struct Adjustment
{
    const TCHAR* Name;
    int& Value;
    int Min, Max, Step;
    const TCHAR* Unit;
    const TCHAR* Hint;
    void Change(int Direction) const;
    FString Display() const;
};

constexpr int MovementRows=8, ShotRows=6;
Adjustment MovementOption(ShotAssists& Config,int Row);
Adjustment ShotOption(ShotAssists& Config,Stroke Type,int Row);
}
