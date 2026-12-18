#include "TennisAthlete.h"
#include "ContinuousCapture.h"
#include "Skin.h"
#include "Misc/Compression.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"

namespace Tennis
{
FVector AthleteFrame::Joint(int I) const
{
    const auto& P=Points[I];
    return FVector(P[0],P[1],P[2])*.1;
}

FQuat AthleteFrame::Racket() const
{
    return FRotationMatrix::MakeFromXY(FVector(Axis[0],Axis[1],Axis[2]),FVector(Normal[0],Normal[1],Normal[2])).ToQuat();
}

int AthleteFrame::Support() const
{
    int Mask=0;
    for (int I=0;I<2;++I)
        if (Joint(13+I).Z<16.25 && FMath::Min(Joint(15+I).Z,Joint(17+I).Z)<15.5) Mask|=1<<I;
    return Mask;
}

const AthleteFrame& MotionClip::At(double Time) const
{
    return Frames[FMath::Clamp(Center+FMath::RoundToInt(Time*Hz),0,Count-1)];
}

FVector MotionClip::Position(double Time) const
{
    const double AtFrame=FMath::Clamp(Center+Time*Hz,0.,double(Count-1));
    const int I=FMath::Min(FMath::FloorToInt(AtFrame),Count-2);
    const auto P=FMath::Lerp(Track[I],Track[I+1],float(AtFrame-I));
    return FVector(P.X,P.Y,0);
}

FVector MotionClip::Velocity(double Time) const
{
    return (Position(Time+.015)-Position(Time-.015))/.03;
}

void MotionClip::Index()
{
    FVector2f Sum(0,0);
    for (int I=0;I<Count;++I)
    {
        Track[I]=Sum;
        const auto& F=Frames[I];
        Sum+=FVector2f(F.Pace[0],F.Pace[1])/Hz;
    }
    const auto Origin=Track[Center];
    for (auto& P : Track) P-=Origin;
    const auto& Hit=Frames[Center];
    Foot=Hit.Support();
    Entry=Velocity(-.28);
    Exit=Velocity(.28);
    if (Kind!=MotionKind::Drive && Kind!=MotionKind::Cut) return;

    FVector Markers[21];
    for (int I=0;I<21;++I) Markers[I]=Hit.Joint(I);
    const HumanPose Body=PoseFromJoints(Markers,-9.);
    Palm=Body.Wrist[1]+Body.HandDirection[1]*8.5;
    Shaft=Hit.Racket().GetAxisX();
    const double HandSpeed=(At(.04).Joint(8)-At(-.04).Joint(8)).Size()/.08;
    // The 5th to 95th percentile of wrist speeds differs by wing in the court trials.
    Effort=Side>0 ? FMath::SmoothStep(500.,800.,HandSpeed) : FMath::SmoothStep(345.,605.,HandSpeed);
    Plant=-.32;
    for (int I=Center-1;I>=Center-32;--I)
    {
        if (Frames[I].Support()) continue;
        Plant=(I+1-Center)/double(Hz);
        break;
    }
    Release=.46;
    const int Earliest=Center+FMath::RoundToInt(16+Effort*12);
    for (int I=Earliest;I<Center+48;++I)
    {
        const int Down=Frames[I].Support();
        if (Down && (Down!=Foot || Down==3 || I>=Earliest+15))
        {
            Release=(I-Center)/double(Hz);
            break;
        }
    }
}

FString MotionClip::Source() const
{
    return FString::Printf(TEXT("P%02d-%02d@%d"),int(Player),int(Trial),int(SourceFrame));
}

bool AthleteBank::Load()
{
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectContentDir()/TEXT("Player/Athlete.opt"))) || Bytes.Num()<=16)
        return false;
    FMemoryReader Header(Bytes);
    int32 Magic, Hz, Frames, Count;
    Header << Magic << Hz << Frames << Count;
    if (Magic!=0x31485441 || Hz!=MotionClip::Hz || Frames!=MotionClip::Count || Count<1 || Count>4096) return false;
    static_assert(sizeof(AthleteFrame)==71*sizeof(int16));
    TArray<uint8> Data;
    Data.SetNumUninitialized(Count*(8+Frames*sizeof(AthleteFrame)));
    if (!FCompression::UncompressMemory(NAME_Zlib,Data.GetData(),Data.Num(),Bytes.GetData()+16,Bytes.Num()-16)) return false;
    FMemoryReader Reader(Data);
    *this=AthleteBank{};
    Clips.Reserve(Count);
    for (int I=0;I<Count;++I)
    {
        auto& Clip=Clips.AddDefaulted_GetRef();
        uint8 Type;
        Reader << Type << Clip.Side << Clip.Player << Clip.Trial << Clip.SourceFrame;
        Clip.Kind=MotionKind(Type);
        if (Type>uint8(MotionKind::Gather) || (Clip.Kind<=MotionKind::Turn && FMath::Abs(int(Clip.Side))!=1)) return false;
        uint16 Values[71]{};
        for (auto& Frame : Clip.Frames)
        {
            uint16 Delta[71];
            Reader.Serialize(Delta,sizeof(Delta));
            for (int K=0;K<71;++K) Values[K]+=Delta[K];
            FMemory::Memcpy(&Frame,Values,sizeof(Frame));
            if (Frame.Velocity().SizeSquared2D()>800.*800.) return false;
        }
        Clip.Index();
        switch (Clip.Kind)
        {
        case MotionKind::Drive:
        case MotionKind::Cut: Arms[Clip.Side>0].Add(I); break;
        case MotionKind::Turn: Turns[Clip.Side>0].Add(I); break;
        case MotionKind::Split: Splits.Add(I); break;
        case MotionKind::Stride: Strides.Add(I); break;
        case MotionKind::Gather: Gathers.Add(I); break;
        }
    }
    UE_LOG(LogTemp,Display,TEXT("Motion adapted from Emmerson, Needham, Williams and Colyer (2026), https://doi.org/10.6084/m9.figshare.32085123.v1 CC BY 4.0 https://creativecommons.org/licenses/by/4.0/"));
    UE_LOG(LogTemp,Display,TEXT("The used tennis motion capture dataset was obtained from https://tennisdb.cs.pollub.pl at the Lublin University of Technology."));
    UE_LOG(LogTemp,Display,TEXT("Athlete bank: %d forehands, %d backhands, %d left and %d right plants, %d splits, %d running passages and %d recoveries"),
        Arms[1].Num(),Arms[0].Num(),Turns[0].Num(),Turns[1].Num(),Splits.Num(),Strides.Num(),Gathers.Num());
    for (const auto& Wing : Arms)
        for (auto StrokeKind : {MotionKind::Drive,MotionKind::Cut})
            if (!Wing.ContainsByPredicate([&](int I) { return Clips[I].Kind==StrokeKind; })) return false;
    return !Reader.IsError() && Reader.AtEnd() && Turns[0].Num() && Turns[1].Num() &&
        Splits.Num() && Strides.Num() && Gathers.Num();
}
}
