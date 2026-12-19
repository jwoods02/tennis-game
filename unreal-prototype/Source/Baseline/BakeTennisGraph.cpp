#include "BakeTennisGraph.h"
#if WITH_EDITOR
#include "TennisAnimInstance.h"
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "AnimationGraphSchema.h"
#include "AnimGraphNode_MotionMatching.h"
#include "AnimGraphNode_PoseSearchHistoryCollector.h"
#include "AnimGraphNode_Inertialization.h"
#include "AnimGraphNode_TwoWayBlend.h"
#include "AnimGraphNode_SequenceEvaluator.h"
#include "AnimGraphNode_PoseSnapshot.h"
#include "AnimGraphNode_Root.h"
#include "BoolColumn.h"
#include "Chooser.h"
#include "ObjectChooser_Asset.h"
#include "Factories/AnimBlueprintFactory.h"
#include "K2Node_VariableGet.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "PoseSearch/PoseSearchDatabase.h"
#include "PoseSearch/PoseSearchSchema.h"
#include "PoseSearch/PoseSearchFeatureChannel_Trajectory.h"
#include "PoseSearch/PoseSearchFeatureChannel_Position.h"
#include "PoseSearch/PoseSearchFeatureChannel_Velocity.h"

namespace
{
UPackage* Folder(const TCHAR* Name)
{
    return CreatePackage(*(FString(TEXT("/Game/MovementStudy/"))+Name));
}

template<class T> T* Asset(const TCHAR* Name)
{
    return NewObject<T>(Folder(Name),Name,RF_Public|RF_Standalone);
}

template<class T> T* AddNode(UEdGraph& Graph,int X,int Y,TFunctionRef<void(T&)> Configure=[](T&){})
{
    FGraphNodeCreator<T> Builder(Graph);
    auto* Node=Builder.CreateNode();
    Configure(*Node);
    Node->NodePosX=X;
    Node->NodePosY=Y;
    Builder.Finalize();
    return Node;
}

template<class T> T& Settings(UEdGraphNode& Node)
{
    auto* Property=FindFProperty<FStructProperty>(Node.GetClass(),TEXT("Node"));
    check(Property && Property->Struct==T::StaticStruct());
    return *Property->ContainerPtrToValuePtr<T>(&Node);
}

void Link(UEdGraphNode& Source,UEdGraphNode& Sink,FName Input=NAME_None)
{
    for (auto* Out : Source.Pins)
    {
        if (Out->Direction!=EGPD_Output) continue;
        for (auto* In : Sink.Pins)
        {
            if (In->Direction!=EGPD_Input) continue;
            if (Input.IsNone() ? !UAnimationGraphSchema::IsPosePin(In->PinType) : In->PinName!=Input) continue;
            if (Sink.GetSchema()->TryCreateConnection(Out,In)) return;
        }
    }
    UE_LOG(LogTemp,Error,TEXT("Cannot connect %s to %s %s"),*Source.GetName(),*Sink.GetName(),*Input.ToString());
}

bool BuildGraph(USkeleton& Skeleton,UAnimSequence* Actions,TFunctionRef<bool(UObject*)> Save)
{
    auto* Factory=NewObject<UAnimBlueprintFactory>();
    Factory->ParentClass=UTennisAnimInstance::StaticClass();
    Factory->TargetSkeleton=&Skeleton;
    Factory->BlueprintType=BPTYPE_Normal;
    const TCHAR* Name=Actions ? TEXT("ABP_Tennis") : TEXT("ABP_Athlete");
    auto* BP=Cast<UAnimBlueprint>(static_cast<UFactory*>(Factory)->FactoryCreateNew(
        UAnimBlueprint::StaticClass(),Folder(Name),Name,RF_Public|RF_Standalone,nullptr,GWarn));
    if (!BP) return false;
    TArray<UAnimGraphNode_Root*> Roots;
    for (UEdGraph* Graph : BP->FunctionGraphs) Graph->GetNodesOfClass(Roots);
    if (Roots.Num()!=1)
    {
        UE_LOG(LogTemp,Error,TEXT("Expected a single graph root, found %d"),Roots.Num());
        return false;
    }
    auto& Root=*Roots[0];
    auto& Graph=*Root.GetGraph();
    auto* Match=AddNode<UAnimGraphNode_MotionMatching>(Graph,-1460,-230,[](auto& Node)
    {
        auto& MM=Settings<FAnimNode_MotionMatching>(Node);
        auto Set=[&](const TCHAR* Field,auto Value)
        {
            FProperty* P=FindFProperty<FProperty>(MM.StaticStruct(),Field);
            check(P->GetSize()==sizeof(Value));
            *P->ContainerPtrToValuePtr<decltype(Value)>(&MM)=Value;
        };
        Set(TEXT("bUseInertialBlend"),true);
        Set(TEXT("BlendTime"),.14f);
        Set(TEXT("SearchThrottleTime"),.045f);
        Set(TEXT("PoseJumpThresholdTime"),FFloatInterval(-.22f,.22f));
        Set(TEXT("PlayRate"),FFloatInterval(.82f,1.24f));
    });
    auto* Inertia=AddNode<UAnimGraphNode_Inertialization>(Graph,-1060,-230);
    UEdGraphNode* Action;
    if (Actions)
        Action=AddNode<UAnimGraphNode_SequenceEvaluator>(Graph,-1060,100,[&](auto& Node)
        {
            auto& Eval=Settings<FAnimNode_SequenceEvaluator>(Node);
            auto* Sequence=FindFProperty<FObjectProperty>(Eval.StaticStruct(),TEXT("Sequence"));
            Sequence->SetObjectPropertyValue_InContainer(&Eval,Actions);
        });
    else
        Action=AddNode<UAnimGraphNode_PoseSnapshot>(Graph,-1060,100,[](auto& Node)
        {
            Settings<FAnimNode_PoseSnapshot>(Node).Mode=ESnapshotSourceMode::SnapshotPin;
        });
    auto* Blend=AddNode<UAnimGraphNode_TwoWayBlend>(Graph,-690,-80,[&](auto& Node)
    {
        auto& Mixer=Node.BlendNode;
        auto* Always=FindFProperty<FBoolProperty>(Mixer.StaticStruct(),TEXT("bAlwaysUpdateChildren"));
        check(Always);
        Always->SetPropertyValue_InContainer(&Mixer,!Actions);
    });
    auto* History=AddNode<UAnimGraphNode_PoseSearchHistoryCollector>(Graph,-390,-80,[](auto& Node)
    {
        auto& Collector=Settings<FAnimNode_PoseSearchHistoryCollector>(Node);
        Collector.PoseCount=12;
        Collector.SamplingInterval=.0333333f;
    });
    auto ConnectValue=[&](const TCHAR* Property,UEdGraphNode& Sink,FName Pin,int X,int Y)
    {
        auto* Get=AddNode<UK2Node_VariableGet>(Graph,X,Y,[&](auto& Node){ Node.VariableReference.SetSelfMember(Property); });
        Link(*Get,Sink,Pin);
    };
    if (Actions) ConnectValue(TEXT("ActionTime"),*Action,TEXT("ExplicitTime"),-1380,145);
    ConnectValue(TEXT("ActionWeight"),*Blend,TEXT("Alpha"),-965,305);
    Link(*Match,*Inertia);
    Link(*Inertia,*Blend,TEXT("A"));
    Link(*Action,*Blend,TEXT("B"));
    Link(*Blend,*History);
    Link(*History,Root);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    return BP->Status!=BS_Error && Save(BP);
}

UPoseSearchSchema* BuildSchema(USkeleton& Skeleton,bool Athlete=false)
{
    auto* Schema=Asset<UPoseSearchSchema>(Athlete ? TEXT("AthleteSchema") : TEXT("TennisSchema"));
    Schema->AddSkeleton(&Skeleton);
    Schema->SampleRate=50;
    auto* Path=NewObject<UPoseSearchFeatureChannel_Trajectory>(Schema);
    Path->Samples.Reset();
    for (float T : {-.12f,.12f,.30f})
    {
        auto& S=Path->Samples.AddDefaulted_GetRef();
        S.Offset=T;
        S.Flags=int32(EPoseSearchTrajectoryFlags::PositionXY | EPoseSearchTrajectoryFlags::VelocityXY);
        S.Weight=T<0 ? .55f : 1.f;
    }
    if (Athlete)
    {
        auto& S=Path->Samples.AddDefaulted_GetRef();
        S.Offset=.4f;
        S.Flags=int32(EPoseSearchTrajectoryFlags::PositionXY);
        S.Weight=.62f;
    }
    Path->Weight=Athlete ? 6 : 4;
    Schema->AddChannel(Path);
    for (const TCHAR* Joint : {TEXT("foot_l"),TEXT("foot_r"),TEXT("pelvis"),TEXT("hand_r"),TEXT("racket")})
    {
        const bool Foot=FCString::Strncmp(Joint,TEXT("foot"),4)==0;
        auto* Position=NewObject<UPoseSearchFeatureChannel_Position>(Schema);
        Position->Bone.BoneName=Joint;
        Position->OriginBone.BoneName=TEXT("root");
        Position->InputQueryPose=EInputQueryPose::UseCharacterPose;
        Position->Weight=Foot ? 1.f : .35f;
        Schema->AddChannel(Position);
        if (Foot)
        {
            auto* Velocity=NewObject<UPoseSearchFeatureChannel_Velocity>(Schema);
            Velocity->Bone.BoneName=Joint;
            Velocity->OriginBone.BoneName=TEXT("root");
            Velocity->InputQueryPose=EInputQueryPose::UseCharacterPose;
            Velocity->Weight=.65f;
            Schema->AddChannel(Velocity);
        }
    }
    Schema->PostEditChange();
    return Schema;
}

UChooserTable* BuildChooser(UPoseSearchDatabase* Ready,UPoseSearchDatabase* Run,UPoseSearchDatabase* Recover,bool Athlete=false)
{
    auto* Table=Asset<UChooserTable>(Athlete ? TEXT("ChooseAthlete") : TEXT("ChooseFootwork"));
    Table->OutputObjectType=UPoseSearchDatabase::StaticClass();
    Table->ContextData.Reset();
    Table->ContextData.AddDefaulted_GetRef().InitializeAs<FContextObjectTypeClass>();
    Table->ContextData.Last().GetMutable<FContextObjectTypeClass>().Class=UTennisAnimInstance::StaticClass();
    for (auto* DB : {Ready,Run,Recover})
    {
        auto& Row=Table->ResultsStructs.AddDefaulted_GetRef();
        Row.InitializeAs<FAssetChooser>();
        Row.GetMutable<FAssetChooser>().Asset=DB;
    }
    using Cell=EBoolColumnCellValue;
    auto Filter=[&](FName Property,TArray<Cell> Values)
    {
        auto& Entry=Table->ColumnsStructs.AddDefaulted_GetRef();
        Entry.InitializeAs<FBoolColumn>();
        auto& Column=Entry.GetMutable<FBoolColumn>();
        Column.InputValue.InitializeAs<FBoolContextProperty>();
        Column.InputValue.GetMutable<FBoolContextProperty>().Binding.PropertyBindingChain={Property};
        Column.RowValuesWithAny=MoveTemp(Values);
    };
    Filter(TEXT("Stationary"),{Cell::MatchTrue,Cell::MatchFalse,Cell::MatchFalse});
    Filter(TEXT("Sprinting"),{Cell::MatchAny,Cell::MatchTrue,Cell::MatchFalse});
    Table->Compile(true);
    return Table;
}
}

bool BakeTennisGraph(USkeleton& Skeleton,UAnimSequence& Steps,UAnimSequence& Ready,UAnimSequence& Actions,
    const Tennis::RecordedRally::Library& Library,TFunctionRef<bool(UObject*)> Save)
{
    auto* Schema=BuildSchema(Skeleton);
    auto Database=[&](const TCHAR* Name)
    {
        auto* DB=Asset<UPoseSearchDatabase>(Name);
        DB->Schema=Schema;
        DB->PoseSearchMode=EPoseSearchMode::BruteForce;
        DB->ContinuingPoseCostBias=-.15f;
        return DB;
    };
    auto* Idle=Database(TEXT("ReadyDB"));
    auto* Run=Database(TEXT("ChaseDB"));
    auto* Recover=Database(TEXT("RecoveryDB"));
    FPoseSearchDatabaseAnimationAsset Loop;
    Loop.AnimAsset=&Ready;
    Idle->AddAnimationAsset(Loop);
    using FClips=Tennis::RecordedRally::Library;
    int First=0;
    for (const auto& Range : Library.Recoveries)
    {
        const int End=First+FMath::DivideAndRoundUp(Range.End-Range.Start,FClips::Stride);
        const bool Sprint=Range.Start>=Library.SprintStart;
        int Begin=First+7;
        auto AddRange=[&](int Last)
        {
            if (Last-Begin<5) return;
            FPoseSearchDatabaseAnimationAsset Entry;
            Entry.AnimAsset=&Steps;
            Entry.SamplingRange=FFloatInterval(float(Begin)/FClips::IndexHz,float(Last)/FClips::IndexHz);
            (Sprint ? Run : Recover)->AddAnimationAsset(Entry);
        };
        if (Sprint)
        {
            // Some shuttle drills turn towards the fence. Leave room to blend out before that turn.
            for (int I=First;I<End;++I)
            {
                const auto& At=Library.Frames[Range.Start+(I-First)*FClips::Stride];
                if ((At.Joint(4)-At.Joint(3)).GetSafeNormal2D().Y>=-.32) continue;
                AddRange(FMath::Min(I-6,End-18));
                Begin=FMath::Max(Begin,I+1);
            }
        }
        AddRange(End-18);
        First=End;
    }
    if (!Save(Schema) || !Save(Idle) || !Save(Run) || !Save(Recover)) return false;
    auto* Table=BuildChooser(Idle,Run,Recover);
    return Save(Table) && BuildGraph(Skeleton,&Actions,Save);
}

bool BakeAthleteGraph(USkeleton& Skeleton,UAnimSequence& Steps,UAnimSequence& Ready,
    const TArray<FAthletePassage>& Ranges,TFunctionRef<bool(UObject*)> Save)
{
    auto* Schema=BuildSchema(Skeleton,true);
    auto Database=[&](const TCHAR* Name)
    {
        auto* DB=Asset<UPoseSearchDatabase>(Name);
        DB->Schema=Schema;
        DB->PoseSearchMode=EPoseSearchMode::BruteForce;
        DB->ContinuingPoseCostBias=-.28f;
        return DB;
    };
    auto* Idle=Database(TEXT("AthleteReadyDB"));
    auto* Run=Database(TEXT("AthleteChaseDB"));
    auto* Recover=Database(TEXT("AthleteRecoveryDB"));
    FPoseSearchDatabaseAnimationAsset Loop;
    Loop.AnimAsset=&Ready;
    Idle->AddAnimationAsset(Loop);
    for (const auto& Take : Ranges)
    {
        FPoseSearchDatabaseAnimationAsset Entry;
        Entry.AnimAsset=&Steps;
        Entry.SamplingRange=Take.Range;
        (Take.Sprint ? Run : Recover)->AddAnimationAsset(Entry);
    }
    if (!Save(Schema) || !Save(Idle) || !Save(Run) || !Save(Recover)) return false;
    auto* Table=BuildChooser(Idle,Run,Recover,true);
    return Save(Table) && BuildGraph(Skeleton,nullptr,Save);
}
#endif
