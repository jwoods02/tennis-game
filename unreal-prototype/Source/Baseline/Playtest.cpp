#include "BaselineGameMode.h"
#include "TennisAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonWriter.h"

void ABaselineGameMode::Record(const TCHAR* Kind,bool Far,FVector Stick)
{
    if (PlaytestFile.IsEmpty()) return;
    const auto& Actor=Far ? Match.Opponent : Game;
    FString Line;
    auto Json=TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&Line);
    Json->WriteObjectStart();
    auto Vector=[&](const TCHAR* Key,FVector Value,bool Reverse=false)
    {
        Json->WriteArrayStart(Key);
        for (double Component : {Reverse ? -Value.X : Value.X,Reverse ? -Value.Y : Value.Y,Value.Z})
            Json->WriteValue(FMath::RoundToDouble(Component*100)/100);
        Json->WriteArrayEnd();
    };
    Json->WriteValue(TEXT("event"),Kind);
    if (FCString::Strcmp(Kind,TEXT("feed"))==0)
    {
        FString Revision;
        if (FParse::Value(FCommandLine::Get(),TEXT("PlaytestRevision="),Revision))
            Json->WriteValue(TEXT("revision"),Revision);
        Json->WriteValue(TEXT("rallySeed"),Match.Random.GetInitialSeed());
    }
    Json->WriteValue(TEXT("ms"),FMath::RoundToInt(Game.Time*1000));
    Json->WriteValue(TEXT("point"),Game.FeedNumber);
    Json->WriteValue(TEXT("hits"),Match.Hits);
    Json->WriteValue(TEXT("actor"),Far ? TEXT("cpu") : TEXT("human"));
    Json->WriteValue(TEXT("mode"),bDrills ? TEXT("drill") : bTrial ? TEXT("practice") : TEXT("rally"));
    Json->WriteValue(TEXT("automated"),bDemo || bPracticeCheck || bWatching);
    Json->WriteValue(TEXT("recorded"),true);
    if (Actor.Settings.Athletes)
    {
        const auto& M=Actor.Motion;
        const auto& Plan=M.Plan;
        const auto& Bank=*Actor.Settings.Athletes;
        Json->WriteValue(TEXT("engine"),TEXT("athlete"));
        Json->WriteValue(TEXT("footwork"),Tennis::Name(M.Action));
        Json->WriteValue(TEXT("support"),M.Support);
        Json->WriteValue(TEXT("hipYaw"),FMath::RadiansToDegrees(M.Hips));
        Json->WriteValue(TEXT("shoulderYaw"),FMath::RadiansToDegrees(M.Shoulders));
        Json->WriteValue(TEXT("load"),M.Load);
        Json->WriteValue(TEXT("speedMps"),Actor.Velocity.Size2D()*.01);
        if (Plan.Valid() && (Actor.Holding || Actor.Committed || Actor.Released || M.StrokeWeight(Actor)>.01))
        {
            Json->WriteValue(TEXT("form"),Tennis::Name(Plan.Form));
            Json->WriteValue(TEXT("source"),Bank.Clips[Plan.Shot].Source());
            Json->WriteValue(TEXT("pressure"),Plan.Pressure);
            Json->WriteValue(TEXT("playRate"),Plan.Rate);
            Json->WriteValue(TEXT("pathScale"),Plan.PathScale);
            Json->WriteValue(TEXT("hipShiftCm"),M.Arc.Shift.Size());
            Json->WriteValue(TEXT("fitErrorCm"),M.Arc.Error);
            Json->WriteValue(TEXT("velocityErrorMps"),M.Arc.SpeedError*.01);
            Json->WriteValue(TEXT("demand"),Plan.Demand);
            Json->WriteValue(TEXT("releaseLeadMs"),M.ShotLead*1000.);
            Json->WriteValue(TEXT("exitMs"),Plan.Exit*1000.);
            Vector(TEXT("plannedVelocity"),Plan.Carry,Far);
        }
    }
    if (Lab.Native)
    {
        auto LogPose=[&](const TCHAR* Name,const FMovementLab& Player)
        {
            auto* Instance=Player.GraphInstance();
            if (!Instance) return;
            FString Database;
            int Entries=0;
            float Time=0;
            Json->WriteObjectStart(Name);
            if (Instance->Inspect(Database,Entries,Time))
            {
                Json->WriteValue(TEXT("database"),Database);
                Json->WriteValue(TEXT("poseMs"),FMath::RoundToInt(Time*1000));
            }
            Json->WriteValue(TEXT("actionMs"),FMath::RoundToInt(Instance->ActionTime*1000));
            Json->WriteValue(TEXT("actionWeight"),Instance->ActionWeight);
            const auto* Mesh=Instance->GetOwningComponent();
            Vector(TEXT("leftFoot"),Mesh->GetSocketLocation(TEXT("foot_l")));
            Vector(TEXT("rightFoot"),Mesh->GetSocketLocation(TEXT("foot_r")));
            Vector(TEXT("grip"),Mesh->GetSocketLocation(TEXT("racket")));
            Json->WriteObjectEnd();
        };
        LogPose(TEXT("humanPose"),Lab);
        LogPose(TEXT("cpuPose"),OpponentLab);
    }
    Json->WriteValue(TEXT("wing"),Actor.Side>0 ? TEXT("forehand") : TEXT("backhand"));
    const TCHAR* Shots[]={TEXT("topspin"),TEXT("flat"),TEXT("slice"),TEXT("lob")};
    Json->WriteValue(TEXT("stroke"),Shots[int(Actor.Return)]);
    const bool Tap=Actor.Settings.Athletes && Actor.Controlled && Actor.Motion.Held<.153;
    Json->WriteValue(TEXT("intent"),Far || bDemo ? Match.Decision : Tap ? TEXT("tap") : Actor.Controlled ? TEXT("held") : TEXT("manual"));
    Json->WriteValue(TEXT("assists"),Actor.Assist ? Actor.Settings.Help.Name() : TEXT("CPU"));
    if (Actor.Assist && (FCString::Strcmp(Kind,TEXT("load"))==0 || FCString::Strcmp(Kind,TEXT("shot"))==0))
        Json->WriteValue(TEXT("assistSettings"),Actor.Settings.Help.Encode());
    Json->WriteValue(TEXT("holding"),Actor.Holding);
    Json->WriteValue(TEXT("committed"),Actor.Committed);
    Json->WriteValue(TEXT("charge"),Actor.Charge);
    Json->WriteValue(TEXT("releaseInMs"),FMath::RoundToInt(Actor.ReleaseIn*1000));
    if (Actor.HitFrame && Actor.ApexFrame)
    {
        Json->WriteValue(TEXT("contactPhase"),Actor.WindowName());
        Json->WriteValue(TEXT("fromApexMs"),FMath::RoundToInt(Actor.FromApex()*1000));
        Json->WriteValue(TEXT("greenMs"),FMath::RoundToInt(Actor.GreenTime()*1000));
    }
    Json->WriteValue(TEXT("timingMs"),FMath::RoundToInt(Actor.Error*1000));
    Json->WriteValue(TEXT("assistCm"),FMath::RoundToInt(Actor.AssistDistance));
    Json->WriteValue(TEXT("carryCm"),FMath::RoundToInt(Actor.CarryDistance));
    Json->WriteValue(TEXT("cpuLevel"),Match.LevelName());
    Json->WriteValue(TEXT("rescued"),Actor.Rescued);
    Json->WriteValue(TEXT("quality"),Actor.Quality);
    Json->WriteValue(TEXT("balance"),Actor.Balance);
    Json->WriteValue(TEXT("gapCm"),FVector::Dist2D(Actor.Setup,Actor.Player));
    Json->WriteValue(TEXT("horizontalKmh"),Game.B.V.Size2D()*.036);
    if (Actor.State==Tennis::Phase::Outgoing)
    {
        Vector(TEXT("strings"),Actor.Racket.Centre,Far);
        Vector(TEXT("face"),Actor.Racket.Normal,Far);
        Vector(TEXT("racketVelocity"),Actor.Racket.Velocity,Far);
        Json->WriteValue(TEXT("offsetCm"),Actor.Racket.Offset);
        Json->WriteValue(TEXT("incomingKmh"),Actor.Racket.IncomingPace);
        Json->WriteValue(TEXT("blockWeight"),Actor.BlockWeight());
        Json->WriteValue(TEXT("residualMs"),Actor.Racket.Residual*1000);
        Json->WriteValue(TEXT("swingForwardMps"),Actor.Delivery.Forward*.01);
        Json->WriteValue(TEXT("swingLiftRatio"),Actor.Delivery.Lift);
    }
    Json->WriteValue(TEXT("netCm"),Game.B.NetClearance);
    Json->WriteValue(TEXT("bounces"),Game.B.Bounces);
    Json->WriteValue(TEXT("feedback"),Actor.Feedback);
    Json->WriteValue(TEXT("miss"),Actor.MissReason);
    const bool Manual=!Far && !bDemo;
    if (!Manual) Json->WriteValue(TEXT("plannedReleaseMs"),FMath::RoundToInt(Match.ReleaseAt*1000));
    if (Manual && Actor.ShowBar())
    {
        Json->WriteValue(TEXT("contactInMs"),FMath::RoundToInt(Actor.ContactIn()*1000));
        Json->WriteValue(TEXT("barMs"),FMath::RoundToInt(Actor.ReleaseMark()*1000));
        Json->WriteValue(TEXT("barLocked"),Actor.Released);
        Json->WriteValue(TEXT("inGreen"),Actor.InGreen());
    }
    Json->WriteValue(TEXT("result"),Game.Feedback);
    Json->WriteValue(TEXT("score"),Match.Score());
    Json->WriteValue(TEXT("court"),Game.Settings.Value(Tennis::Setting::Surface));
    Json->WriteValue(TEXT("air"),Game.Settings.Value(Tennis::Setting::Air));
    Json->WriteValue(TEXT("movement"),Game.Settings.Value(Tennis::Setting::Movement));
    Vector(TEXT("ball"),Game.B.P);
    Vector(TEXT("velocity"),Game.B.V);
    Vector(TEXT("spin"),Game.B.Spin);
    Vector(TEXT("human"),Game.Player);
    Vector(TEXT("cpu"),Match.Opponent.Player,true);
    Vector(TEXT("humanVelocity"),Game.Velocity);
    Vector(TEXT("cpuVelocity"),Match.Opponent.Velocity,true);
    Vector(TEXT("stick"),Stick);
    Vector(TEXT("aim"),Actor.Target(),Far);
    Vector(TEXT("setup"),Actor.Setup,Far);
    Vector(TEXT("contact"),Actor.Contact,Far);
    if (Far || bDemo) Vector(TEXT("decisionAim"),Match.Placement,Far);
    Json->WriteObjectEnd();
    Json->Close();
    Line+=TEXT("\n");
    if (!FFileHelper::SaveStringToFile(Line,*PlaytestFile,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,
        &IFileManager::Get(),FILEWRITE_Append|FILEWRITE_AllowRead))
    {
        UE_LOG(LogTemp,Warning,TEXT("Cannot append to playtest %s"),*PlaytestFile);
        PlaytestFile.Reset();
    }
}

Tennis::Event ABaselineGameMode::PlayStep(FVector Stick)
{
    using namespace Tennis;
    const bool Far=Match.FarReceiving;
    const auto& Receiver=Far ? Match.Opponent : Game;
    const bool Held=Receiver.Holding;
    const int Points=Match.Played;
    // Let one ball go past in playback to exercise point logging and the next feed.
    const bool AutoReturn=bDemo && !bDrills && (bContinuous || Match.Played>0 || Match.Hits<6);
    const Event E=Match.Tick(Game,Stick,AutoReturn);
    if (LoggedFeed!=Game.FeedNumber)
    {
        LoggedFeed=Game.FeedNumber;
        Record(TEXT("feed"),false,Stick);
    }
    if ((Far || bDemo) && Held!=Receiver.Holding && Receiver.State==Phase::Incoming)
        Record(Held ? TEXT("release") : TEXT("decision"),Far,Stick);
    if (E==Event::Feed) Record(TEXT("opening"),true,Stick);
    if (E==Event::Hit) Record(TEXT("shot"),Far,Stick);
    if (E==Event::Bounce) Record(TEXT("bounce"),Far,Stick);
    if (E==Event::Fence) Record(TEXT("fence"),Far,Stick);
    if (E==Event::Net) Record(TEXT("net"),Far,Stick);
    if (E==Event::Miss) Record(TEXT("miss"),Far,Stick);
    if (Points!=Match.Played) Record(TEXT("end"),Far,Stick);
    if (Game.Time>=NextSample && (Game.State==Phase::Incoming || Game.State==Phase::Outgoing))
    {
        Record(TEXT("sample"),Match.FarReceiving,Stick);
        NextSample=Game.Time+.1;
    }
    return E;
}
