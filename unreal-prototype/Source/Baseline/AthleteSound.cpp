#include "BaselineGameMode.h"
#include "Components/AudioComponent.h"
#include "Misc/FileHelper.h"
#include "Sound/SoundWaveProcedural.h"

namespace
{
constexpr int Hz=24000;

struct CourtSound
{
    FRandomStream Random;
    TArray<int16> Samples;
    double Tone=0, Pan, Level, Wall[2]{};

    CourtSound(FVector Origin,int Seed,int Length) : Random(Seed)
    {
        Pan=FMath::Clamp(Origin.Y/1130.,-.58,.58);
        Level=1.-.38*FMath::SmoothStep(-1170.,1450.,Origin.X);
        Samples.Reserve(2*Length);
    }

    double Noise(double Colour)
    {
        Tone+=Colour*(Random.FRandRange(-1.f,1.f)-Tone);
        return Tone;
    }

    void Add(double Signal)
    {
        const int Frame=Samples.Num()/2;
        for (int I : {0,1})
        {
            const double Gain=Level*FMath::Sqrt(.5*(1.+(I ? Pan : -Pan)));
            const double Direct=Signal*Gain*27100.;
            double Reflections=0;
            for (int Delay : {I ? 447 : 583,I ? 1210 : 1102,I ? 1917 : 2164})
                if (Frame>=Delay) Reflections+=.15*Samples[2*(Frame-Delay)+I];
            Wall[I]+=.42*(Reflections-Wall[I]);
            Samples.Add(int16(FMath::Clamp(Direct+Wall[I],-32000.,32000.)));
        }
    }
};
}

void ABaselineGameMode::PlaySamples(UAudioComponent& Channel,const TArray<int16>& Samples)
{
    if (bFilm && bDemo && Match.Started)
    {
        const int Start=2*FMath::RoundToInt(Game.Time*Hz);
        if (Soundtrack.Num()<Start+Samples.Num()) Soundtrack.SetNumZeroed(Start+Samples.Num(),EAllowShrinking::No);
        for (int I=0;I<Samples.Num();++I)
            Soundtrack[Start+I]=int16(FMath::Clamp(int(Soundtrack[Start+I])+Samples[I],-32767,32767));
    }
    if (FApp::IsUnattended()) return;
    Channel.Stop();
    auto* Wave=NewObject<USoundWaveProcedural>(this);
    Wave->SetSampleRate(Hz);
    Wave->NumChannels=2;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()),Samples.Num()*sizeof(int16));
    Channel.SetSound(Wave);
    Channel.Play();
}

void ABaselineGameMode::WriteCourtAudio()
{
    const int Length=FMath::RoundToInt(ReviewSeconds*Hz)*2;
    Soundtrack.SetNumZeroed(Length);
    const TArrayView<const uint8> Data(reinterpret_cast<const uint8*>(Soundtrack.GetData()),Length*sizeof(int16));
    if (!FFileHelper::SaveArrayToFile(Data,*(FilmFolder/TEXT("Court.pcm"))))
        UE_LOG(LogTemp,Error,TEXT("Cannot save athlete court audio"));
}

void ABaselineGameMode::PlayTennisSound(Tennis::Event E,double Power)
{
    using namespace Tennis;
    const bool Hit=E==Event::Hit || E==Event::Feed;
    const bool Fence=E==Event::Fence, Net=E==Event::Net;
    const auto& Player=Match.FarReceiving ? Game : Match.Opponent;
    const double Clean=Hit ? Player.Quality*(1.-FMath::SmoothStep(2.,11.,Player.Racket.Offset)) : 0.;
    const double Brush=Hit ? FMath::Clamp(Game.B.Spin.Size()/310.,.13,1.) : 0.;
    const double Gain=Hit ? .67+.32*Power : Fence ? .48 : Net ? .36 : .21+.34*Power;
    const double Bounce=FMath::SmoothStep(40.,510.,FMath::Abs(Game.B.V.Z));
    const double Pitch=Hit ? 388.+85.*Clean+45.*Power : Fence ? 735. : Net ? 134. : 204.+47.*Bounce;
    const double Body=Hit ? 108.+23.*Power : Fence ? 74. : Net ? 67. : 112.+41.*Bounce;
    const double Surface=Game.B.Court.Friction;
    CourtSound Sound(Game.B.P,FMath::RoundToInt(Game.Time*Hz),6000);
    double Bass=0, Shell=0;
    for (int I=0;I<6000;++I)
    {
        const double T=double(I)/Hz;
        const double Air=Sound.Noise(.71);
        Shell+=.25*(Air-Shell);
        Bass+=.054*(Shell-Bass);
        const double Snap=(Air-Bass)*FMath::Exp(-T*(Hit ? 165. : Net || Fence ? 36. : 123.));
        const double Thud=FMath::Sin(2*PI*T*(Body+72.*FMath::Exp(-78.*T)))*FMath::Exp(-T*46.);
        const double Strings=FMath::Sin(2*PI*T*Pitch)*FMath::Exp(-T*(97.-30.*Clean));
        const double Ring=FMath::Sin(2*PI*T*Pitch*1.72)*FMath::Exp(-T*112.);
        const double Scuff=(Shell-Bass)*FMath::Exp(-T*(Hit ? 52. : 86.));
        const double Pop=(.46*Thud+.21*Strings+.14*Ring);
        const double Texture=.57*Snap+Scuff*(Hit ? .85+.59*Brush : .5+.46*Surface)+1.72*Bass*FMath::Exp(-T*35.);
        Sound.Add(Gain*(Texture+Pop)*FMath::SmoothStep(0.,.0006,T));
    }
    PlaySamples(*ImpactSound,Sound.Samples);
    SoundUntil=Game.Time+.26;
}

void ABaselineGameMode::Footstep(bool Far,double Elapsed)
{
    auto& State=Feet[int(Far)];
    auto& Channel=*Shoes[int(Far)];
    const auto& Player=Far ? Match.Opponent : Game;
    const auto& Model=Far ? OpponentLab : Lab;
    if (State.LastPoint!=Game.FeedNumber)
    {
        State={};
        State.LastPoint=Game.FeedNumber;
        Channel.Stop();
    }
    if (State.Until>0)
    {
        State.Until-=Elapsed;
        if (State.Until<=0) Channel.Stop();
    }
    bool Contact=false;
    for (int I : {0,1})
    {
        const double Height=Model.SoleHeight(I);
        if (Height>5.) State.Raised[I]=true;
        if (Height<1.6 && State.Raised[I])
        {
            Contact=true;
            State.Raised[I]=false;
        }
    }
    if (!Contact || State.Until>.055) return;
    const double Pace=FMath::SmoothStep(65.,555.,Player.Velocity.Size2D());
    const double Stop=FMath::SmoothStep(200.,530.,FMath::Abs(Player.TurnPlant.Entry));
    const double Brake=Player.TurnPlant.Active() ? Stop : Player.Motion.Load*.22;
    const double Force=FMath::Max(Pace,Brake);
    if (Force<.07) return;
    CourtSound Sound(Far ? -Player.Player : Player.Player,Evaluations[int(Far)],3900);
    const double Pitch=Sound.Random.FRandRange(880.f,1220.f);
    for (int I=0;I<3900;++I)
    {
        const double T=double(I)/Hz;
        const double Noise=Sound.Noise(.33);
        const double Rubber=FMath::Sin(2.*PI*T*Pitch*(.72+3.7*T)+.9*FMath::Sin(T*351.)+.44*Noise);
        const double Scuff=Noise*FMath::Exp(-T*31.);
        const double Tap=FMath::Sin(2.*PI*T*(119.-380.*T))*FMath::Exp(-T*57.);
        const double Grip=Rubber*FMath::SmoothStep(.005,.036,T)*FMath::Exp(-T*21.);
        Sound.Add(Force*(.155*Scuff+.096*Tap+.135*Brake*Grip)*FMath::SmoothStep(0.,.0025,T));
    }
    State.Until=.168;
    PlaySamples(Channel,Sound.Samples);
}
