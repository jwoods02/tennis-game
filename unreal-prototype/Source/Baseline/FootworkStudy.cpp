#include "BaselineGameMode.h"
#include "Athlete.h"

void ABaselineGameMode::StudyPose(Tennis::Pose& P)
{
    const int Frame=FMath::RoundToInt32(Game.Time*60);
    if (Frame<285 || Frame>=465) return;
    FString Sample;
    auto Vector=[&](FVector V){ Sample+=FString::Printf(TEXT(" %.8f %.8f %.8f"),V.X,V.Y,V.Z); };
    for (FVector V : {Game.Player,Game.Velocity,Game.B.P,Game.B.V,Game.B.Spin,Match.Opponent.Player,Game.Contact}) Vector(V);
    UE_LOG(LogTemp,Display,TEXT("StudyGame %d %d %d%s"),Frame,Match.Hits,int(Game.State),*Sample);
    Sample.Reset();
    for (FVector V : {P.Hip,P.Chest,P.Hands[0],P.Hands[1],P.Ankles[0],P.Ankles[1],P.Axis,P.Face}) Vector(V);
    UE_LOG(LogTemp,Display,TEXT("StudyBase %d%s %.5f %.5f %.5f %.5f %.5f"),Frame,*Sample,
        P.FootYaw[0],P.FootYaw[1],P.Hips,P.Turn,P.Look);
    if (StudyTrack.Num())
    {
        TArray<FString> Fields;
        StudyTrack[Frame-285].ParseIntoArray(Fields,TEXT(","),false);
        const bool FittedGrip=Fields.Num()==45;
        const bool AuthoredArms=Fields.Num()==43 || FittedGrip;
        if ((!AuthoredArms && Fields.Num()!=32) || FCString::Atoi(*Fields[0])!=Frame)
        {
            UE_LOG(LogTemp,Error,TEXT("Invalid study row %d"),Frame);
            FPlatformMisc::RequestExit(false);
            return;
        }
        auto Value=[&](int N){ return FCString::Atod(*Fields[N]); };
        auto Point=[&](int N){ return FVector(Value(N),Value(N+1),Value(N+2)); };
        P.Hip=Point(1);
        P.Chest=Point(4);
        P.Hands[0]=Point(7);
        P.Hands[1]=Point(10);
        P.Axis=Point(19).GetSafeNormal();
        P.Face=FVector::VectorPlaneProject(Point(22),P.Axis).GetSafeNormal();
        P.Racket=P.Hands[1]+P.Axis*Tennis::Racquet::PalmToCenter;
        P.Hips=Value(27);
        P.Turn=Value(28);
        P.Look=Value(29);
        if (AuthoredArms)
        {
            P.ArmControl=Value(32);
            P.FreePalm=Point(39);
            P.LookPitch=Value(42);
        }
        if (FittedGrip)
        {
            P.GripRoll=Value(43);
            P.GripDiagonal=Value(44);
            P.GripFit=P.ArmControl;
        }
        const FQuat Lean=FQuat::FindBetweenNormals(FVector::UpVector,(P.Chest-P.Hip).GetSafeNormal());
        const FVector Across=Lean.RotateVector(FRotator(0,P.Turn+90,0).Vector());
        for (int i=0;i<2;++i)
        {
            P.Ankles[i]=Point(13+3*i);
            P.FootYaw[i]=Value(25+i);
            P.Heel[i]=Value(30+i);
            P.Shoulders[i]=P.Chest+Across*(i ? 20 : -20);
            const FVector Reach=P.Hands[i]-P.Shoulders[i];
            P.Shoulders[i]+=Reach.GetSafeNormal()*FMath::Clamp(Reach.Size()-56.,0.,7.);
            const FVector Pole(-34,i ? 30 : -30,-38);
            P.Elbows[i]=P.Shoulders[i]+(AuthoredArms ? FMath::Lerp(Pole,Point(33+3*i),P.ArmControl) : Pole);
        }
    }
    Sample.Reset();
    for (FVector V : {P.Racket,P.Axis,P.Face}) Vector(V);
    UE_LOG(LogTemp,Display,TEXT("StudyPose %d %.5f %.5f %.5f %.5f%s"),Frame,P.Hips,P.Turn,P.Heel[0],P.Heel[1],*Sample);
}
