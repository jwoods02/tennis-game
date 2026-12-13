#include "CourtLibrary.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PoseSearch/PoseSearchIndex.h"
#include "Serialization/MemoryReader.h"

namespace Tennis
{
CourtLibrary::Features::Features(const StepTake& T)
    :Values{T.Duration/.16f, FMath::Min(T.Loading,.35f)/.3f,
        T.Stride.X/36.f, T.Stride.Y/49.f, T.Entry.X/135.f, T.Entry.Y/135.f, T.Exit.X/132.f, T.Exit.Y/125.f,
        T.From/54.f, T.To/46.f, T.Takeoff.X/38.f, T.Takeoff.Y/39.f, T.Landing.X/38.f, T.Landing.Y/38.f,
        T.Open/57.f, T.Close/49.f}
{
}

bool CourtLibrary::Load()
{
    static_assert(sizeof(StepTake)==832);
    TArray<uint8> Bytes;
    const FString Path=FPaths::ProjectContentDir()/TEXT("Player/CourtSteps.opt");
    if (!FFileHelper::LoadFileToArray(Bytes,*Path) || Bytes.Num()<16) return false;
    FMemoryReader Reader(Bytes);
    int32 Magic=0, Count=0, Frames=0, Size=0;
    Reader << Magic << Count << Frames << Size;
    if (Magic!=0x31505453 || Count<StepMatch::Count || Count>20000 || Frames!=StepTake::Frames ||
        Size!=sizeof(StepTake) || Bytes.Num()!=16+Count*Size) return false;
    TArray<StepTake> Loaded;
    Loaded.SetNumUninitialized(Count);
    Reader.Serialize(Loaded.GetData(),Count*Size);
    for (const StepTake& T : Loaded)
    {
        if (T.Foot<0 || T.Foot>1 || !(T.Duration>=.09f && T.Duration<.6f) || !(T.Support>=0 && T.Support<20)) return false;
        const Features Input(T);
        for (float F : Input.Values)
            if (!FMath::IsFinite(F) || FMath::Abs(F)>30.f) return false;
        float Last=0;
        for (const auto& S : T.Curve)
        {
            if (!(S.Progress>=Last && S.Progress<=1 && S.Lift>=0 && S.Lift<=40 && FMath::Abs(S.Sway)<=40 &&
                S.Roll>=0 && S.Roll<=60 && FMath::Abs(S.Facing)<=180 && FMath::Abs(S.Knee)<40 &&
                S.Height>40 && S.Height<135 && FMath::Abs(S.Hips)<=150 && FMath::Abs(S.Turn)<=160 &&
                FMath::Abs(S.LeanX)<50 && FMath::Abs(S.LeanY)<50)) return false;
            Last=S.Progress;
        }
        if (T.Curve[0].Progress!=0 || Last!=1) return false;
    }
    Steps=MoveTemp(Loaded);
    Index.Reset(Count);
    for (const auto& T : Steps) Index.Emplace(T);
    UE_LOG(LogTemp,Display,TEXT("Court library loaded %d steps. Derived and retargeted from Emmerson, Needham, Williams and Colyer (2026), https://doi.org/10.6084/m9.figshare.32085123.v1 CC BY 4.0 https://creativecommons.org/licenses/by/4.0/"),Count);
    return true;
}

StepMatch CourtLibrary::Match(const StepRequest& R) const
{
    StepMatch Best;
    if (!Steps.Num()) return Best;
    Best.Mirror=R.Foot ? 1 : -1;
    auto Mirror=[&](FVector V) { return FVector2f(float(V.X),float(V.Y*Best.Mirror)); };
    StepTake T{};
    T.Duration=R.Swing;
    T.Loading=R.Loading;
    T.Stride=Mirror(R.End-R.Start);
    T.Entry=Mirror(R.Entry.GetClampedToMaxSize2D(395.));
    T.Exit=Mirror(R.Exit.GetClampedToMaxSize2D(395.));
    T.From=R.From*Best.Mirror;
    T.To=R.To*Best.Mirror;
    T.Takeoff=Mirror(R.Start-R.Root);
    T.Landing=Mirror(R.End-R.Arrival);
    T.Open=R.Open*Best.Mirror;
    T.Close=R.Close*Best.Mirror;
    const Features Query(T);
    float Scores[StepMatch::Count];
    for (float& Score:Scores) Score=FLT_MAX;
    for (int i=0;i<Steps.Num();++i)
    {
        const float Cost=UE::PoseSearch::CompareFeatureVectors(Query.Values,Index[i].Values);
        if (Cost>=Scores[StepMatch::Count-1]) continue;
        int Slot=StepMatch::Count-1;
        while (Slot>0 && Cost<Scores[Slot-1])
        {
            Scores[Slot]=Scores[Slot-1];
            Best.Takes[Slot]=Best.Takes[Slot-1];
            --Slot;
        }
        Scores[Slot]=Cost;
        Best.Takes[Slot]=&Steps[i];
    }
    float Total=0;
    for (int i=0;i<StepMatch::Count;++i)
    {
        Best.Weights[i]=FMath::Exp(.65f*(Scores[0]-Scores[i]));
        Total+=Best.Weights[i];
    }
    for (int i=0;i<StepMatch::Count;++i)
    {
        Best.Weights[i]/=Total;
        Best.Seconds+=Best.Takes[i]->Duration*Best.Weights[i];
        Best.Support+=Best.Takes[i]->Support*Best.Weights[i];
    }
    return Best;
}

StepSample StepMatch::Sample(double Time) const
{
    StepSample Frame{};
    if (!Takes[0]) return Frame;
    constexpr int Last=StepTake::Frames-1;
    const float Tick=FMath::Clamp(float(Time),0.f,1.f)*Last;
    const int n=FMath::Min(Last-1,int(Tick));
    const float U=Tick-n;
    auto Read=[&](float StepSample::*Field)
    {
        float Value=0;
        for (int i=0;i<Count;++i)
        {
            const auto& F=Takes[i]->Curve;
            const float A=F[FMath::Max(0,n-1)].*Field, B=F[n].*Field;
            const float C=F[n+1].*Field, D=F[FMath::Min(n+2,Last)].*Field;
            Value+=Weights[i]*FMath::CubicInterp(B,(C-A)*.5f,C,(D-B)*.5f,U);
        }
        return Value;
    };
    Frame.Progress=FMath::Clamp(Read(&StepSample::Progress),0.f,1.f);
    Frame.Sway=Mirror*Read(&StepSample::Sway);
    Frame.Lift=FMath::Max(0.f,Read(&StepSample::Lift));
    Frame.Roll=Read(&StepSample::Roll);
    Frame.Facing=Mirror*Read(&StepSample::Facing);
    Frame.Knee=Mirror*Read(&StepSample::Knee);
    Frame.Height=Read(&StepSample::Height);
    Frame.Hips=Mirror*Read(&StepSample::Hips);
    Frame.Turn=Mirror*Read(&StepSample::Turn);
    Frame.LeanX=Read(&StepSample::LeanX);
    Frame.LeanY=Mirror*Read(&StepSample::LeanY);
    return Frame;
}
}
