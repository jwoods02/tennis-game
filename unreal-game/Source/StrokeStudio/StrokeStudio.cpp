#include "CoreMinimal.h"
#include "Editor.h"
#include "Framework/Docking/TabManager.h"
#include "IPythonScriptPlugin.h"
#include "LevelEditor.h"
#include "ToolMenus.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/Text/STextBlock.h"

class FStrokeStudioModule : public IModuleInterface
{
    TWeakPtr<SDockTab> Tab;
    TSharedPtr<STextBlock> Status;
    FTSTicker::FDelegateHandle Startup;

    void StartupModule() override
    {
        if (IsRunningCommandlet() || !GIsEditor) return;
        UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FStrokeStudioModule::AddMenu));
        if (FParse::Param(FCommandLine::Get(), TEXT("StrokeStudio")))
        {
            Startup = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([this](float)
            {
                auto* Python = IPythonScriptPlugin::Get();
                if (!GEditor || !Python || !Python->IsPythonInitialized() || !GEditor->GetEditorWorldContext().World()
                    || !FModuleManager::GetModuleChecked<FLevelEditorModule>("LevelEditor").GetLevelEditorTabManager()) return true;
                Open();
                return false;
            }), 1.f);
        }
    }

    void ShutdownModule() override
    {
        FTSTicker::GetCoreTicker().RemoveTicker(Startup);
        UToolMenus::UnRegisterStartupCallback(this);
        UToolMenus::UnregisterOwner(this);
        if (auto LiveTab = Tab.Pin()) LiveTab->RequestCloseTab();
    }

    void AddMenu()
    {
        FToolMenuOwnerScoped Owner(this);
        auto* Menu = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Window");
        Menu->FindOrAddSection("WindowLayout").AddMenuEntry("StrokeStudio",
            INVTEXT("Stroke Studio"), INVTEXT("Open the 4F4 forehand in Sequencer"), FSlateIcon(),
            FUIAction(FExecuteAction::CreateRaw(this, &FStrokeStudioModule::Open)));
    }

    FReply Run(const FString& Action)
    {
        auto* Python = IPythonScriptPlugin::Get();
        if (!Python || !Python->IsPythonInitialized())
        {
            Status->SetText(INVTEXT("Waiting for Unreal Python. Try Open again."));
            return FReply::Handled();
        }
        FPythonCommandEx Cmd;
        Cmd.ExecutionMode = EPythonCommandExecutionMode::EvaluateStatement;
        Cmd.Command = FString::Printf(TEXT("stroke_studio.%s"), *Action);
        if (Python->ExecPythonCommand(TEXT("import sys, unreal\n"
                "studio_dir = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir() + 'Scripts')\n"
                "if studio_dir not in sys.path: sys.path.insert(0, studio_dir)\n"
                "import stroke_studio")) && Python->ExecPythonCommandEx(Cmd))
        {
            Status->SetText(FText::FromString(Cmd.CommandResult.TrimQuotes()));
        }
        else
        {
            UE_LOG(LogTemp, Error, TEXT("Stroke Studio: %s"), *Cmd.CommandResult);
            Status->SetText(FText::FromString(Cmd.CommandResult.IsEmpty() ?
                TEXT("Studio could not load. See the Output Log.") : Cmd.CommandResult.Right(240)));
        }
        return FReply::Handled();
    }

    TSharedRef<SWidget> Button(const FText& Label, FString Action)
    {
        return SNew(SButton).Text(Label).HAlign(HAlign_Center).ContentPadding(FMargin(5, 6))
            .OnClicked_Lambda([this, Action] { return Run(Action); });
    }

    void Open()
    {
        if (!Tab.IsValid())
        {
            auto Panel = SNew(SDockTab).Label(INVTEXT("Stroke Studio")).TabRole(ETabRole::PanelTab)
            [
                SNew(SScrollBox)
                + SScrollBox::Slot().Padding(12, 12, 12, 2)
                [
                    SNew(STextBlock).Text(INVTEXT("4F4    /    Forehand"))
                    .Font(FCoreStyle::GetDefaultFontStyle("Bold", 15))
                ]
                + SScrollBox::Slot().Padding(12, 4, 12, 10)
                [
                    SNew(STextBlock).Text(INVTEXT("Lublin 3DTennisDS    ·    85 samples    ·    100 Hz"))
                    .ColorAndOpacity(FLinearColor(.48f, .81f, .74f)).AutoWrapText(true)
                ]
                + SScrollBox::Slot().Padding(8, 0)
                [
                    SNew(SUniformGridPanel).SlotPadding(FMargin(3))
                    + SUniformGridPanel::Slot(0, 0)[Button(INVTEXT("Open 4F4"), TEXT("open_studio()"))]
                    + SUniformGridPanel::Slot(1, 0)[Button(INVTEXT("Contact"), TEXT("contact()"))]
                    + SUniformGridPanel::Slot(0, 1)[Button(INVTEXT("Play  1×"), TEXT("play(1)"))]
                    + SUniformGridPanel::Slot(1, 1)[Button(INVTEXT("Play  ¼×"), TEXT("play(.25)"))]
                    + SUniformGridPanel::Slot(0, 2)[Button(INVTEXT("Court view"), TEXT("view('Court')"))]
                    + SUniformGridPanel::Slot(1, 2)[Button(INVTEXT("Side view"), TEXT("view('Side')"))]
                    + SUniformGridPanel::Slot(0, 3)[Button(INVTEXT("Front view"), TEXT("view('Front')"))]
                    + SUniformGridPanel::Slot(1, 3)[Button(INVTEXT("Toggle rig"), TEXT("toggle_rig()"))]
                ]
                + SScrollBox::Slot().Padding(11, 8)
                [
                    Button(INVTEXT("Bake new animation"), TEXT("bake()"))
                ]
                + SScrollBox::Slot().Padding(12, 6)
                [
                    SAssignNew(Status, STextBlock).AutoWrapText(true)
                ]
            ];
            Tab = Panel;
            auto Manager = FModuleManager::GetModuleChecked<FLevelEditorModule>("LevelEditor").GetLevelEditorTabManager();
            Manager->InsertNewDocumentTab("StrokeStudio", FTabManager::FLiveTabSearch(LevelEditorTabIds::LevelEditorSelectionDetails), Panel);
        }
        Run(TEXT("open_studio()"));
        // Animation Mode opens its Details tab while loading the rig.
        if (auto LiveTab = Tab.Pin()) LiveTab->ActivateInParent(ETabActivationCause::SetDirectly);
    }
};

IMPLEMENT_MODULE(FStrokeStudioModule, StrokeStudio)
