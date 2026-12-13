#include "OpticalMotion.h"
#include "Athlete.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"

namespace Tennis
{
FQuat OpticalFrame::Racket(int Wing) const
{
    return FRotationMatrix::MakeFromXZ((*this)[23]-(*this)[22],(*this)[24]*Wing).ToQuat();
}

FVector OpticalFrame::Strings() const
{
    return (*this)[22]+((*this)[23]-(*this)[22]).GetSafeNormal()*(Racquet::ButtToPalm+Racquet::PalmToCenter);
}

OpticalFrame StrokeCapture::Sample(double Frame) const
{
    const int Last=Samples.Num()-1;
    const double F=FMath::Clamp(Frame,0.,double(Last));
    const int I=FMath::Min(Last-1,FMath::FloorToInt32(F));
    OpticalFrame Out;
    const auto& A=Samples[FMath::Max(0,I-1)];
    const auto& B=Samples[I];
    const auto& C=Samples[I+1];
    const auto& D=Samples[FMath::Min(Last,I+2)];
    for (int j=0;j<OpticalFrame::Size;++j)
        Out.Markers[j]=FMath::CubicInterp(B.Markers[j],(C.Markers[j]-A.Markers[j])*.5f,
            C.Markers[j],(D.Markers[j]-B.Markers[j])*.5f,float(F-I));
    return Out;
}

void StrokeCapture::Describe()
{
    Impact=Sample(Strike);
    Reach=Impact.Strings();
    Velocity=(Sample(Strike+1.5).Strings()-Sample(Strike-1.5).Strings())*(Hz/3.);
    const double Pre=FMath::Min(.2,double(Strike/Hz));
    Approach=(Impact[0]-Sample(Strike-Pre*Hz)[0])/Pre;
    Stagger=Wing*(Impact[6].X-Impact[14].X);
    // Estimate a constant hand socket in racket space. Marker offsets are noisy during acceleration.
    for (int i=0;i<2;++i)
    {
        FVector Socket{};
        for (int k=-9;k<=6;++k)
        {
            const auto F=Sample(Strike+k*Hz*.014);
            Socket+=F.Racket(Wing).UnrotateVector(F[22]-F[i ? 19 : 11])/16;
        }
        Socket.X+=Racquet::ButtToPalm+(i ? 0. : 9.5);
        const double Sign=i ? 1. : -1.;
        const double Tilt=FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(Socket.X,FMath::Sqrt(
            Socket.Y*Socket.Y+Socket.Z*Socket.Z))),36.,54.);
        const double Grip=Wing>0 ? 18. : i ? 20. : 8.;
        Diagonal[i]=-Sign*FMath::Lerp(Grip,Tilt-12.71,.055);
        const double Bearing=FMath::RadiansToDegrees(FMath::Atan2(-Socket.Y,Socket.Z));
        const double Roll=Bearing+Sign*FMath::RadiansToDegrees(FMath::Atan2(2.8,10.48*FMath::Cos(FMath::DegreesToRadians(Tilt))));
        const double Base=i ? (Wing>0 ? 33. : 133.) : 102.;
        const double Bias=Wing>0 ? 3. : i ? -6. : 5.;
        PalmRoll[i]=Base+FMath::Clamp(FMath::FindDeltaAngleDegrees(Base,Roll)+Bias,-18.,18.);
        if (Wing>0) PalmRoll[i]=FMath::Lerp(44.,PalmRoll[i],.38);
        else if (!i) PalmRoll[i]=FMath::Lerp(106.,PalmRoll[i],.27);
    }
}

bool StrokeLibrary::Load()
{
    const FString Path=FPaths::ProjectContentDir()/TEXT("Player/Groundstrokes.opt");
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes,*Path) || Bytes.Num()<12) return false;
    FMemoryReader Reader(Bytes);
    int32 Magic=0, Count=0, Size=0;
    Reader << Magic << Count << Size;
    if (Magic!=0x3154504f || Size!=OpticalFrame::Size || Count<2 || Count>1024) return false;
    static_assert(sizeof(OpticalFrame)==OpticalFrame::Size*3*sizeof(float));
    TArray<StrokeCapture> Loaded;
    int Wings=0;
    for (int i=0;i<Count;++i)
    {
        if (Reader.TotalSize()-Reader.Tell()<24) return false;
        auto& C=Loaded.AddDefaulted_GetRef();
        int32 N=0;
        Reader << C.Player << C.Wing << C.Shot << N << C.Hz << C.Strike;
        if ((C.Wing!=1 && C.Wing!=-1) || !(C.Hz>=30 && C.Hz<=500) || N<10 || N>3000 ||
            !(C.Strike>=3 && C.Strike<=N-4) || Reader.TotalSize()-Reader.Tell()<N*int64(sizeof(OpticalFrame))) return false;
        C.Samples.SetNumUninitialized(N);
        Reader.Serialize(C.Samples.GetData(),N*sizeof(OpticalFrame));
        for (const auto& F:C.Samples)
        {
            for (const auto& Vector:F.Markers)
                if (Vector.ContainsNaN() || Vector.GetAbsMax()>2000) return false;
            if (FVector::Dist(F[22],F[23])<50 || (F[24]^(F[23]-F[22])).Size()<30) return false;
        }
        C.Describe();
        Wings|=C.Wing>0 ? 1 : 2;
    }
    if (Wings!=3 || Reader.IsError() || Reader.Tell()!=Reader.TotalSize()) return false;
    Clips=MoveTemp(Loaded);
    UE_LOG(LogTemp,Display,TEXT("Groundstroke library loaded %d captures. The used tennis motion capture dataset was obtained from https://tennisdb.cs.pollub.pl at the Lublin University of Technology."),Count);
    return true;
}

const StrokeCapture* StrokeLibrary::Select(const DriveMotion& D,FVector Reach,FVector Run,Stroke Type,double Charge) const
{
    const StrokeCapture* Best=nullptr;
    double MinCost=DBL_MAX;
    const double Lift=Type==Stroke::Flat ? .16 : Type==Stroke::Loop ? .72 : .35;
    const double Pace=950+1020*Charge;
    const double Movement=FMath::SmoothStep(45.,290.,Run.Size2D());
    const double Stagger=D.StepThrough ? 68. : FMath::Lerp(47.,27.,Movement);
    for (const auto& C:Clips)
    {
        if (C.Wing!=D.Wing) continue;
        const FVector Difference=C.Reach-Reach;
        const double Cost=FMath::Square(Difference.X/25)+FMath::Square(Difference.Y/18)+FMath::Square(Difference.Z/14)
            +FMath::Square((C.Approach.Y-Run.Y*.64)/150)+FMath::Square((C.Approach.X-Run.X*.5)/220)
            +FMath::Square((C.Stagger-Stagger)/46)+FMath::Square((C.Velocity.X-Pace)/780)
            +FMath::Square((C.Velocity.Z-C.Velocity.X*Lift)/720)
            +FMath::Square((C.Impact[24].Z+.08)/.47);
        if (Cost<MinCost)
        {
            MinCost=Cost;
            Best=&C;
        }
    }
    return Best;
}
}
