#if WITH_DEV_AUTOMATION_TESTS

#include "AssetRegistry/AssetRegistryModule.h"
#include "Curves/CurveFloat.h"
#include "Editor.h"
#include "Engine/Selection.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "SearchEverywhereCommands.h"
#include "SearchEverywhereModule.h"
#include "SearchEverywhereModel.h"
#include "SSearchEverywhere.h"
#include "Styling/AppStyle.h"
#include "UObject/Package.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/SWindow.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSearchEverywhereProviderDiscoveryTest,
	"SearchEverywhere.Providers.Discovery",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSearchEverywhereProviderDiscoveryTest::RunTest(const FString& Parameters)
{
	if (!GEditor)
	{
		AddError(TEXT("GEditor is unavailable."));
		return false;
	}

	UWorld* World = GEditor->GetEditorWorldContext().World();
	if (!World)
	{
		AddError(TEXT("The editor world is unavailable."));
		return false;
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Name = FName(TEXT("SearchEverywhereE2EActor"));
	SpawnParameters.ObjectFlags = RF_Transient;
	AActor* TestActor = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, SpawnParameters);
	if (!TestActor)
	{
		AddError(TEXT("Failed to create the transient actor used by the provider test."));
		return false;
	}
	TestActor->SetActorLabel(TEXT("Search Everywhere E2E Actor"));

	UPackage* TestPackage = CreatePackage(TEXT("/Game/SearchEverywhereE2E/DA_SearchEverywhereE2E"));
	UCurveFloat* TestAsset = NewObject<UCurveFloat>(
		TestPackage,
		TEXT("DA_SearchEverywhereE2E"),
		RF_Public | RF_Standalone);
	FAssetRegistryModule::AssetCreated(TestAsset);
	bool bTestConsoleCommandExecuted = false;
	IConsoleManager& ConsoleManager = IConsoleManager::Get();
	IConsoleCommand* TestConsoleCommandObject = ConsoleManager.RegisterConsoleCommand(
		TEXT("SearchEverywhere.TestCommand"),
		TEXT("Automation-only Search Everywhere console command."),
		FConsoleCommandDelegate::CreateLambda([&bTestConsoleCommandExecuted]()
		{
			bTestConsoleCommandExecuted = true;
		}));
	IConsoleVariable* TestConsoleVariableObject = ConsoleManager.RegisterConsoleVariable(
		TEXT("SearchEverywhere.TestCVar"),
		42,
		TEXT("Automation-only Search Everywhere console variable."));

	FSearchEverywhereModel Model;
	Model.Refresh();
	const FSearchEverywhereResultCounts Counts = Model.GetCounts();

	TestTrue(TEXT("The transient project asset is discoverable"), Counts.Assets > 0);
	TestTrue(TEXT("The current editor world exposes at least one searchable actor"), Counts.Actors > 0);
	TestTrue(TEXT("The level editor exposes at least one executable action"), Counts.Actions > 0);
	TestTrue(TEXT("The settings registry exposes at least one searchable property"), Counts.Settings > 0);
	TestTrue(TEXT("The editor console exposes at least one searchable command or CVar"), Counts.Consoles > 0);
	TestEqual(TEXT("Provider totals match the gathered result count"), Counts.Total(), Model.GetAllResults().Num());

	TArray<FSearchEverywhereResultPtr> AssetResults;
	Model.Search(TEXT("DA_SearchEverywhereE2E"), AssetResults, 100);
	const FSearchEverywhereResultPtr* AssetResult = AssetResults.FindByPredicate([](const FSearchEverywhereResultPtr& Result)
	{
		return Result.IsValid() && Result->Kind == ESearchEverywhereResultKind::Asset;
	});
	TestNotNull(TEXT("The asset query returns the temporary project asset"), AssetResult);
	if (AssetResult && AssetResult->IsValid())
	{
		TestTrue(TEXT("The asset result has an open action"), static_cast<bool>((*AssetResult)->ExecuteAction));
		TestTrue(TEXT("The asset result has a Content Browser locate action"), static_cast<bool>((*AssetResult)->SecondaryAction));
	}

	TArray<FSearchEverywhereResultPtr> ActorResults;
	Model.Search(TEXT("Search Everywhere E2E Actor"), ActorResults, 100);
	const FSearchEverywhereResultPtr* ActorResult = ActorResults.FindByPredicate([](const FSearchEverywhereResultPtr& Result)
	{
		return Result.IsValid() && Result->Kind == ESearchEverywhereResultKind::Actor;
	});
	TestNotNull(TEXT("The actor query returns the transient editor actor"), ActorResult);
	if (ActorResult && ActorResult->IsValid())
	{
		(*ActorResult)->Execute();
		TestTrue(TEXT("Executing the actor result selects the actor"), GEditor->GetSelectedActors()->IsSelected(TestActor));
	}

	const FSearchEverywhereResultPtr* ExecutableAction = Model.GetAllResults().FindByPredicate([](const FSearchEverywhereResultPtr& Result)
	{
		return Result.IsValid() && Result->Kind == ESearchEverywhereResultKind::Action && Result->CanExecute();
	});
	TestNotNull(TEXT("At least one executable level editor action is discoverable"), ExecutableAction);
	if (ExecutableAction && ExecutableAction->IsValid())
	{
		TestTrue(TEXT("The action result delegates execution to an editor action"), static_cast<bool>((*ExecutableAction)->ExecuteAction));
	}

	const FSearchEverywhereResultPtr* MainMenuCommand = Model.GetAllResults().FindByPredicate([](const FSearchEverywhereResultPtr& Result)
	{
		return Result.IsValid()
			&& Result->Kind == ESearchEverywhereResultKind::Action
			&& Result->DebugIdentity.StartsWith(TEXT("Menu:"))
			&& Result->CanExecute();
	});
	TestNotNull(TEXT("At least one executable top menu entry is discoverable"), MainMenuCommand);
	if (MainMenuCommand && MainMenuCommand->IsValid())
	{
		TestTrue(TEXT("The top menu entry delegates execution to its existing action"), static_cast<bool>((*MainMenuCommand)->ExecuteAction));
	}

	TArray<FSearchEverywhereResultPtr> PluginActionResults;
	Model.Search(TEXT("plugins"), PluginActionResults, 100, ESearchEverywhereResultKind::Action);
	const FSearchEverywhereResultPtr* PluginsAction = PluginActionResults.FindByPredicate([](const FSearchEverywhereResultPtr& Result)
	{
		return Result.IsValid()
			&& Result->Title.Equals(TEXT("Plugins"), ESearchCase::IgnoreCase)
			&& Result->DebugIdentity.Equals(TEXT("TabSpawner:PluginsEditor"));
	});
	TestNotNull(TEXT("The direct Plugins main menu action is discoverable"), PluginsAction);
	if (PluginsAction && PluginsAction->IsValid())
	{
		TestTrue(TEXT("Editor tab actions use a breadcrumb subtitle"), (*PluginsAction)->Subtitle.Contains(TEXT(" > ")));
		(*PluginsAction)->Execute();
		const TSharedPtr<SDockTab> PluginsTab = FGlobalTabmanager::Get()->FindExistingLiveTab(FName(TEXT("PluginsEditor")));
		TestTrue(TEXT("Executing the Plugins action opens the Plugins tab"), PluginsTab.IsValid());
		if (PluginsTab.IsValid())
		{
			PluginsTab->RequestCloseTab();
		}
	}

	const FSearchEverywhereResultPtr* ConsoleCommand = Model.GetAllResults().FindByPredicate([](const FSearchEverywhereResultPtr& Result)
	{
		return Result.IsValid()
			&& Result->Kind == ESearchEverywhereResultKind::Console
			&& Result->Title.Equals(TEXT("SearchEverywhere.TestCommand"), ESearchCase::IgnoreCase);
	});
	const FSearchEverywhereResultPtr* ConsoleVariable = Model.GetAllResults().FindByPredicate([](const FSearchEverywhereResultPtr& Result)
	{
		return Result.IsValid()
			&& Result->Kind == ESearchEverywhereResultKind::Console
			&& Result->Title.Equals(TEXT("SearchEverywhere.TestCVar"), ESearchCase::IgnoreCase)
			&& Result->Subtitle.StartsWith(TEXT("CVar = 42"));
	});
	TestNotNull(TEXT("Registered console commands are discoverable"), ConsoleCommand);
	TestNotNull(TEXT("Console variables are discoverable with their current value"), ConsoleVariable);
	if (ConsoleCommand && ConsoleCommand->IsValid())
	{
		(*ConsoleCommand)->Execute();
		TestTrue(TEXT("Console command results execute through the editor console executor"), bTestConsoleCommandExecuted);
	}

	const FSearchEverywhereResultPtr* EditorSetting = Model.GetAllResults().FindByPredicate([](const FSearchEverywhereResultPtr& Result)
	{
		return Result.IsValid()
			&& Result->Kind == ESearchEverywhereResultKind::Settings
			&& Result->DebugIdentity.StartsWith(TEXT("Settings:Editor."));
	});
	const FSearchEverywhereResultPtr* ProjectSetting = Model.GetAllResults().FindByPredicate([](const FSearchEverywhereResultPtr& Result)
	{
		return Result.IsValid()
			&& Result->Kind == ESearchEverywhereResultKind::Settings
			&& Result->DebugIdentity.StartsWith(TEXT("Settings:Project."));
	});
	TestNotNull(TEXT("Editor Preferences properties are discoverable"), EditorSetting);
	TestNotNull(TEXT("Project Settings properties are discoverable"), ProjectSetting);
	if (ProjectSetting && ProjectSetting->IsValid())
	{
		TestTrue(TEXT("Settings properties use a breadcrumb subtitle"), (*ProjectSetting)->Subtitle.Contains(TEXT(" > ")));
	}
	if (EditorSetting && EditorSetting->IsValid())
	{
		(*EditorSetting)->Execute();
		const TSharedPtr<SDockTab> SettingsTab = FGlobalTabmanager::Get()->FindExistingLiveTab(FName(TEXT("EditorSettings")));
		TestTrue(TEXT("Executing an Editor Preferences property opens its settings section tab"), SettingsTab.IsValid());
		if (SettingsTab.IsValid())
		{
			SettingsTab->RequestCloseTab();
		}
	}

	TArray<FSearchEverywhereResultPtr> FilteredKindResults;
	Model.Search(TEXT(""), FilteredKindResults, 100, ESearchEverywhereResultKind::Asset);
	TestTrue(TEXT("The Asset tab filter returns at least one result"), FilteredKindResults.Num() > 0);
	TestTrue(TEXT("The Asset tab filter returns only asset results"), FilteredKindResults.ContainsByPredicate([](const FSearchEverywhereResultPtr& Result)
	{
		return !Result.IsValid() || Result->Kind != ESearchEverywhereResultKind::Asset;
	}) == false);
	Model.Search(TEXT(""), FilteredKindResults, 100, ESearchEverywhereResultKind::Action);
	TestTrue(TEXT("The Actions tab filter returns at least one result"), FilteredKindResults.Num() > 0);
	TestTrue(TEXT("The Actions tab filter returns only action results"), FilteredKindResults.ContainsByPredicate([](const FSearchEverywhereResultPtr& Result)
	{
		return !Result.IsValid() || Result->Kind != ESearchEverywhereResultKind::Action;
	}) == false);
	Model.Search(TEXT(""), FilteredKindResults, 100, ESearchEverywhereResultKind::Actor);
	TestTrue(TEXT("The Level Actor tab filter returns at least one result"), FilteredKindResults.Num() > 0);
	TestTrue(TEXT("The Level Actor tab filter returns only actor results"), FilteredKindResults.ContainsByPredicate([](const FSearchEverywhereResultPtr& Result)
	{
		return !Result.IsValid() || Result->Kind != ESearchEverywhereResultKind::Actor;
	}) == false);
	Model.Search(TEXT(""), FilteredKindResults, 100, ESearchEverywhereResultKind::Settings);
	TestTrue(TEXT("The Settings tab filter returns at least one result"), FilteredKindResults.Num() > 0);
	TestTrue(TEXT("The Settings tab filter returns only settings results"), FilteredKindResults.ContainsByPredicate([](const FSearchEverywhereResultPtr& Result)
	{
		return !Result.IsValid() || Result->Kind != ESearchEverywhereResultKind::Settings;
	}) == false);
	Model.Search(TEXT(""), FilteredKindResults, 100, ESearchEverywhereResultKind::Console);
	TestTrue(TEXT("The Console tab filter returns at least one result"), FilteredKindResults.Num() > 0);
	TestTrue(TEXT("The Console tab filter returns only console results"), FilteredKindResults.ContainsByPredicate([](const FSearchEverywhereResultPtr& Result)
	{
		return !Result.IsValid() || Result->Kind != ESearchEverywhereResultKind::Console;
	}) == false);

	const TSharedRef<const FInputChord> Shortcut = FSearchEverywhereCommands::Get().OpenSearch->GetFirstValidChord();
	TestEqual(TEXT("The default shortcut key is T"), Shortcut->Key, EKeys::T);
	TestTrue(TEXT("The default shortcut requires Control"), Shortcut->NeedsControl());
	TestFalse(TEXT("The default shortcut does not require Shift"), Shortcut->NeedsShift());

	const FModifierKeysState ShortcutModifiers(
		false, false,
		true, false,
		false, false,
		false, false,
		false);
	const FKeyEvent ShortcutEvent(EKeys::T, ShortcutModifiers, 0, false, 0, 0);
	TSharedRef<SEditableTextBox> EditorFocusWidget = SNew(SEditableTextBox);
	TSharedRef<SWindow> EditorFocusWindow = SNew(SWindow)
		.ClientSize(FVector2D(480.0f, 240.0f))
		.SupportsMaximize(false)
		.SupportsMinimize(false)
		[EditorFocusWidget];
	FSlateApplication::Get().AddWindow(EditorFocusWindow);
	EditorFocusWindow->BringToFront(false);
	TestTrue(TEXT("The editor host accepts keyboard focus"), FSlateApplication::Get().SetKeyboardFocus(EditorFocusWidget, EFocusCause::SetDirectly));
	const TSharedPtr<SWidget> ExpectedEditorFocus = FSlateApplication::Get().GetKeyboardFocusedWidget();
	TestTrue(TEXT("The editor host owns keyboard focus before opening search"), ExpectedEditorFocus.IsValid());

	const bool bShortcutHandled = FSlateApplication::Get().ProcessKeyDownEvent(ShortcutEvent);
	TestTrue(TEXT("Slate dispatches Ctrl+T to Search Everywhere before conflicting context commands"), bShortcutHandled);
	FSearchEverywhereModule& SearchEverywhereModule = FModuleManager::GetModuleChecked<FSearchEverywhereModule>(TEXT("SearchEverywhere"));
	TestTrue(TEXT("The dispatched shortcut opens the search window"), SearchEverywhereModule.IsSearchWindowOpen());
	SearchEverywhereModule.CloseSearchWindow();
	TestEqual(TEXT("Closing search restores the previous editor keyboard focus"), FSlateApplication::Get().GetKeyboardFocusedWidget(), ExpectedEditorFocus);
	TestTrue(TEXT("Ctrl+T is handled immediately after dismissing search"), FSlateApplication::Get().ProcessKeyDownEvent(ShortcutEvent));
	TestTrue(TEXT("Ctrl+T reopens search immediately after dismissal"), SearchEverywhereModule.IsSearchWindowOpen());
	SearchEverywhereModule.CloseSearchWindow();

	FString UniqueProjectSettingQuery;
	for (const FSearchEverywhereResultPtr& Candidate : Model.GetAllResults())
	{
		if (!Candidate.IsValid() || !Candidate->DebugIdentity.StartsWith(TEXT("Settings:Project.")))
		{
			continue;
		}

		int32 MatchingSettings = 0;
		for (const FSearchEverywhereResultPtr& Other : Model.GetAllResults())
		{
			if (Other.IsValid()
				&& Other->Kind == ESearchEverywhereResultKind::Settings
				&& Other->Title.Equals(Candidate->Title, ESearchCase::IgnoreCase))
			{
				++MatchingSettings;
			}
		}
		if (MatchingSettings == 1)
		{
			UniqueProjectSettingQuery = Candidate->Title;
			break;
		}
	}
	TestFalse(TEXT("A uniquely named Project Settings property is available for the window lifecycle check"), UniqueProjectSettingQuery.IsEmpty());
	if (!UniqueProjectSettingQuery.IsEmpty())
	{
		const FModifierKeysState NoModifiers(false, false, false, false, false, false, false, false, false);
		const FKeyEvent TabEvent(EKeys::Tab, NoModifiers, 0, false, 0, 0);
		const FKeyEvent EnterEvent(EKeys::Enter, NoModifiers, 0, false, 0, 0);
		for (int32 Attempt = 0; Attempt < 3; ++Attempt)
		{
			FSlateApplication::Get().SetKeyboardFocus(EditorFocusWidget, EFocusCause::SetDirectly);
			SearchEverywhereModule.OpenSearchWindow(UniqueProjectSettingQuery);
			TestTrue(TEXT("Project Settings lifecycle search opens"), SearchEverywhereModule.IsSearchWindowOpen());
			FSlateApplication::Get().ProcessKeyDownEvent(TabEvent);
			FSlateApplication::Get().ProcessKeyDownEvent(TabEvent);
			FSlateApplication::Get().ProcessKeyDownEvent(TabEvent);
			TestTrue(TEXT("Enter executes the selected Project Settings result"), FSlateApplication::Get().ProcessKeyDownEvent(EnterEvent));
			TestFalse(TEXT("Executing a setting fully closes Search Everywhere first"), SearchEverywhereModule.IsSearchWindowOpen());

			const TSharedPtr<SDockTab> ProjectSettingsTab = FGlobalTabmanager::Get()->FindExistingLiveTab(FName(TEXT("ProjectSettings")));
			TestTrue(TEXT("The Project Settings tab opens from Search Everywhere"), ProjectSettingsTab.IsValid());
			if (ProjectSettingsTab.IsValid())
			{
				ProjectSettingsTab->RequestCloseTab();
				FSlateApplication::Get().Tick();
				TestFalse(TEXT("The Project Settings tab remains closable after Search Everywhere execution"), FGlobalTabmanager::Get()->FindExistingLiveTab(FName(TEXT("ProjectSettings"))).IsValid());
			}
		}
	}
	EditorFocusWindow->RequestDestroyWindow();

	TSharedRef<SSearchEverywhere> TabTestWidget = SNew(SSearchEverywhere);
	TestEqual(TEXT("The editor action tab is presented as Actions"), SSearchEverywhere::GetTabLabel(SSearchEverywhere::ETab::Actions).ToString(), FString(TEXT("Actions")));
	TestEqual(TEXT("The console result tab is presented as Console"), SSearchEverywhere::GetTabLabel(SSearchEverywhere::ETab::Console).ToString(), FString(TEXT("Console")));
	const ESearchEverywhereResultKind IconKinds[] =
	{
		ESearchEverywhereResultKind::Asset,
		ESearchEverywhereResultKind::Action,
		ESearchEverywhereResultKind::Settings,
		ESearchEverywhereResultKind::Console,
		ESearchEverywhereResultKind::Actor
	};
	TSet<FName> ResultIconNames;
	for (const ESearchEverywhereResultKind Kind : IconKinds)
	{
		const FName IconName = SSearchEverywhere::GetResultIconName(Kind);
		TestFalse(TEXT("Every result kind has a named icon"), IconName.IsNone());
		TestTrue(TEXT("Every result icon resolves in the Unreal app style"), FAppStyle::GetBrush(IconName) != FAppStyle::GetNoBrush());
		ResultIconNames.Add(IconName);
	}
	TestEqual(TEXT("Every result kind uses a distinct icon"), ResultIconNames.Num(), static_cast<int32>(UE_ARRAY_COUNT(IconKinds)));
	TSharedRef<SWindow> TabTestWindow = SNew(SWindow)
		.ClientSize(FVector2D(760.0f, 520.0f))
		.SupportsMaximize(false)
		.SupportsMinimize(false);
	TabTestWindow->SetContent(TabTestWidget);
	FSlateApplication::Get().AddWindow(TabTestWindow);
	TabTestWidget->FocusResultsList();
	TestEqual(TEXT("The search surface starts on All"), TabTestWidget->GetActiveTab(), SSearchEverywhere::ETab::All);

	const FModifierKeysState NoModifiers(false, false, false, false, false, false, false, false, false);
	const FKeyEvent TabEvent(EKeys::Tab, NoModifiers, 0, false, 0, 0);
	TestTrue(TEXT("Tab is handled while the result list owns focus"), FSlateApplication::Get().ProcessKeyDownEvent(TabEvent));
	TestEqual(TEXT("Tab advances to Asset"), TabTestWidget->GetActiveTab(), SSearchEverywhere::ETab::Asset);
	TestEqual(TEXT("The segmented control visibly selects Asset"), TabTestWidget->GetDisplayedTab(), SSearchEverywhere::ETab::Asset);
	FSlateApplication::Get().ProcessKeyDownEvent(TabEvent);
	TestEqual(TEXT("Tab advances from Asset to Actions"), TabTestWidget->GetActiveTab(), SSearchEverywhere::ETab::Actions);
	FSlateApplication::Get().ProcessKeyDownEvent(TabEvent);
	TestEqual(TEXT("Tab advances from Actions to Settings"), TabTestWidget->GetActiveTab(), SSearchEverywhere::ETab::Settings);
	FSlateApplication::Get().ProcessKeyDownEvent(TabEvent);
	TestEqual(TEXT("Tab advances from Settings to Console"), TabTestWidget->GetActiveTab(), SSearchEverywhere::ETab::Console);
	TestEqual(TEXT("The segmented control visibly selects Console"), TabTestWidget->GetDisplayedTab(), SSearchEverywhere::ETab::Console);
	FSlateApplication::Get().ProcessKeyDownEvent(TabEvent);
	TestEqual(TEXT("Tab advances from Console to Level Actor"), TabTestWidget->GetActiveTab(), SSearchEverywhere::ETab::LevelActor);
	FSlateApplication::Get().ProcessKeyDownEvent(TabEvent);
	TestEqual(TEXT("Tab wraps from Level Actor to All"), TabTestWidget->GetActiveTab(), SSearchEverywhere::ETab::All);

	const FModifierKeysState ShiftModifiers(true, false, false, false, false, false, false, false, false);
	const FKeyEvent ShiftTabEvent(EKeys::Tab, ShiftModifiers, 0, false, 0, 0);
	TestTrue(TEXT("Shift+Tab is handled by the search input"), FSlateApplication::Get().ProcessKeyDownEvent(ShiftTabEvent));
	TestEqual(TEXT("Shift+Tab wraps from All to Level Actor"), TabTestWidget->GetActiveTab(), SSearchEverywhere::ETab::LevelActor);
	TestEqual(TEXT("The segmented control visibly wraps to Level Actor"), TabTestWidget->GetDisplayedTab(), SSearchEverywhere::ETab::LevelActor);
	FSlateApplication::Get().ProcessKeyDownEvent(TabEvent);
	TestEqual(TEXT("Tab wraps from Level Actor to All"), TabTestWidget->GetActiveTab(), SSearchEverywhere::ETab::All);
	TestEqual(TEXT("The segmented control visibly wraps to All"), TabTestWidget->GetDisplayedTab(), SSearchEverywhere::ETab::All);

	TestEqual(TEXT("The first result starts selected"), TabTestWidget->GetSelectedResultIndex(), 0);
	const FKeyEvent PageDownEvent(EKeys::PageDown, NoModifiers, 0, false, 0, 0);
	const FKeyEvent PageUpEvent(EKeys::PageUp, NoModifiers, 0, false, 0, 0);
	TestTrue(TEXT("Page Down is handled while the search input owns focus"), FSlateApplication::Get().ProcessKeyDownEvent(PageDownEvent));
	TestTrue(TEXT("Page Down advances the selected result by a visible page"), TabTestWidget->GetSelectedResultIndex() > 0);
	TestTrue(TEXT("Page Up is handled while the search input owns focus"), FSlateApplication::Get().ProcessKeyDownEvent(PageUpEvent));
	TestEqual(TEXT("Page Up clamps the selected result to the beginning"), TabTestWidget->GetSelectedResultIndex(), 0);
	TabTestWidget->FocusResultsList();
	TestTrue(TEXT("Page Down is handled while the result list owns focus"), FSlateApplication::Get().ProcessKeyDownEvent(PageDownEvent));
	TestTrue(TEXT("Page Down advances from the result list without wrapping"), TabTestWidget->GetSelectedResultIndex() > 0);
	TabTestWindow->RequestDestroyWindow();

	FAssetRegistryModule::AssetDeleted(TestAsset);
	TestAsset->ClearFlags(RF_Public | RF_Standalone);
	TestAsset->MarkAsGarbage();
	TestPackage->MarkAsGarbage();
	GEditor->SelectNone(false, true, false);
	World->DestroyActor(TestActor, false, false);
	ConsoleManager.UnregisterConsoleObject(TestConsoleCommandObject, false);
	ConsoleManager.UnregisterConsoleObject(TestConsoleVariableObject, false);

	return true;
}

#endif
