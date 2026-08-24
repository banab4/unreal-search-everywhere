#include "SearchEverywhereModule.h"

#include "Framework/Application/SlateApplication.h"
#include "Framework/Commands/UICommandList.h"
#include "HAL/IConsoleManager.h"
#include "LevelEditor.h"
#include "Logging/LogMacros.h"
#include "SearchEverywhereCommands.h"
#include "SearchEverywhereInputProcessor.h"
#include "SearchEverywhereModel.h"
#include "SSearchEverywhere.h"
#include "Widgets/SWindow.h"

DEFINE_LOG_CATEGORY_STATIC(LogSearchEverywhere, Log, All);

void FSearchEverywhereModule::StartupModule()
{
	FSearchEverywhereCommands::Register();
	InputProcessor = MakeShared<FSearchEverywhereInputProcessor>(
		FSimpleDelegate::CreateLambda([this]() { OpenSearchWindow(); }));
	FSlateApplication::Get().RegisterInputPreProcessor(InputProcessor, EInputPreProcessorType::Editor);

	FLevelEditorModule& LevelEditorModule = FModuleManager::LoadModuleChecked<FLevelEditorModule>(TEXT("LevelEditor"));
	LevelEditorModule.GetGlobalLevelEditorActions()->MapAction(
		FSearchEverywhereCommands::Get().OpenSearch,
		FExecuteAction::CreateLambda([this]() { OpenSearchWindow(); }));

	RegisterConsoleCommands();
	UE_LOG(LogSearchEverywhere, Display, TEXT("Search Everywhere module started."));
}

void FSearchEverywhereModule::ShutdownModule()
{
	UnregisterConsoleCommands();
	CloseSearchWindow();
	if (InputProcessor.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(InputProcessor);
	}
	InputProcessor.Reset();

	if (FModuleManager::Get().IsModuleLoaded(TEXT("LevelEditor")) && FSearchEverywhereCommands::IsRegistered())
	{
		FLevelEditorModule& LevelEditorModule = FModuleManager::GetModuleChecked<FLevelEditorModule>(TEXT("LevelEditor"));
		LevelEditorModule.GetGlobalLevelEditorActions()->UnmapAction(FSearchEverywhereCommands::Get().OpenSearch);
	}

	FSearchEverywhereCommands::Unregister();
	UE_LOG(LogSearchEverywhere, Display, TEXT("Search Everywhere module stopped."));
}

void FSearchEverywhereModule::OpenSearchWindow(const FString& InitialQuery)
{
	if (!FSlateApplication::IsInitialized())
	{
		return;
	}

	if (SearchWindow.IsValid())
	{
		if (!InitialQuery.IsEmpty() && SearchWidget.IsValid())
		{
			SearchWidget->SetQuery(InitialQuery);
		}
		SearchWindow->BringToFront(true);
		SearchWidget->FocusSearchBox();
		return;
	}

	const FVector2D WindowSize(760.0f, 520.0f);
	ParentWindow = FSlateApplication::Get().GetActiveTopLevelWindow();
	PreviousKeyboardFocus = FSlateApplication::Get().GetKeyboardFocusedWidget();
	TSharedRef<SWindow> NewWindow = SNew(SWindow)
		.Title(NSLOCTEXT("SearchEverywhere", "WindowTitle", "Search Everywhere"))
		.ClientSize(WindowSize)
		.SizingRule(ESizingRule::FixedSize)
		.SupportsMaximize(false)
		.SupportsMinimize(false)
		.CreateTitleBar(false)
		.IsTopmostWindow(true)
		.FocusWhenFirstShown(true);

	TSharedRef<SSearchEverywhere> NewWidget = SNew(SSearchEverywhere)
		.InitialQuery(InitialQuery)
		.OnRequestClose(FSimpleDelegate::CreateRaw(this, &FSearchEverywhereModule::CloseSearchWindow))
		.OnRequestExecute(FOnSearchEverywhereExecute::CreateRaw(this, &FSearchEverywhereModule::ExecuteSearchResult));
	NewWindow->SetContent(NewWidget);
	NewWindow->SetOnWindowClosed(FOnWindowClosed::CreateRaw(this, &FSearchEverywhereModule::HandleSearchWindowClosed));
	NewWindow->GetOnWindowDeactivatedEvent().AddRaw(this, &FSearchEverywhereModule::CloseSearchWindow);

	SearchWindow = NewWindow;
	SearchWidget = NewWidget;

	const FSlateRect WorkArea = FSlateApplication::Get().GetPreferredWorkArea();
	const FVector2D Position(
		WorkArea.Left + ((WorkArea.Right - WorkArea.Left) - WindowSize.X) * 0.5f,
		WorkArea.Top + 90.0f);
	NewWindow->MoveWindowTo(Position);

	const TSharedPtr<SWindow> PinnedParentWindow = ParentWindow.Pin();
	if (PinnedParentWindow.IsValid())
	{
		FSlateApplication::Get().AddWindowAsNativeChild(NewWindow, PinnedParentWindow.ToSharedRef());
	}
	else
	{
		FSlateApplication::Get().AddWindow(NewWindow);
	}

	NewWidget->FocusSearchBox();
	UE_LOG(LogSearchEverywhere, Display, TEXT("Search window opened. Query='%s', Results=%d"), *InitialQuery, NewWidget->GetVisibleResultCount());
}

void FSearchEverywhereModule::CloseSearchWindow()
{
	if (SearchWindow.IsValid())
	{
		SearchWindow->RequestDestroyWindow();
	}
}

void FSearchEverywhereModule::ExecuteSearchResult(TSharedPtr<FSearchEverywhereResult> Result, const bool bSecondary)
{
	if (!Result.IsValid())
	{
		return;
	}

	PendingExecution = MoveTemp(Result);
	bPendingSecondaryExecution = bSecondary;
	bRestoreFocusOnClose = false;
	CloseSearchWindow();
}

bool FSearchEverywhereModule::IsSearchWindowOpen() const
{
	return SearchWindow.IsValid();
}

void FSearchEverywhereModule::HandleSearchWindowClosed(const TSharedRef<SWindow>& ClosedWindow)
{
	if (SearchWindow == ClosedWindow)
	{
		const TSharedPtr<SWindow> WindowToRestore = ParentWindow.Pin();
		const TSharedPtr<SWidget> WidgetToRestore = PreviousKeyboardFocus.Pin();
		const TSharedPtr<FSearchEverywhereResult> ResultToExecute = MoveTemp(PendingExecution);
		const bool bSecondaryExecution = bPendingSecondaryExecution;
		const bool bShouldRestoreFocus = bRestoreFocusOnClose;
		SearchWidget.Reset();
		SearchWindow.Reset();
		ParentWindow.Reset();
		PreviousKeyboardFocus.Reset();
		bPendingSecondaryExecution = false;
		bRestoreFocusOnClose = true;

		if (bShouldRestoreFocus && FSlateApplication::IsInitialized() && WindowToRestore.IsValid())
		{
			WindowToRestore->BringToFront(false);
			FSlateApplication::Get().SetKeyboardFocus(
				WidgetToRestore.IsValid() ? WidgetToRestore : WindowToRestore->GetContent(),
				EFocusCause::SetDirectly);
		}
		UE_LOG(LogSearchEverywhere, Display, TEXT("Search window closed."));

		if (ResultToExecute.IsValid())
		{
			ResultToExecute->Execute(bSecondaryExecution);
		}
	}
}

void FSearchEverywhereModule::RegisterConsoleCommands()
{
	IConsoleManager& ConsoleManager = IConsoleManager::Get();
	OpenConsoleCommand = ConsoleManager.RegisterConsoleCommand(
		TEXT("SearchEverywhere.Open"),
		TEXT("Open Search Everywhere. Optional arguments are used as the initial query."),
		FConsoleCommandWithArgsDelegate::CreateLambda([this](const TArray<FString>& Args)
		{
			OpenSearchWindow(FString::Join(Args, TEXT(" ")));
		}),
		ECVF_Default);

	CloseConsoleCommand = ConsoleManager.RegisterConsoleCommand(
		TEXT("SearchEverywhere.Close"),
		TEXT("Close Search Everywhere."),
		FConsoleCommandDelegate::CreateRaw(this, &FSearchEverywhereModule::CloseSearchWindow),
		ECVF_Default);

	DumpConsoleCommand = ConsoleManager.RegisterConsoleCommand(
		TEXT("SearchEverywhere.Dump"),
		TEXT("Log provider counts and matching Search Everywhere results. Optional arguments are used as the query."),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			FSearchEverywhereModel Model;
			Model.Refresh();
			const FSearchEverywhereResultCounts Counts = Model.GetCounts();
			const FString Query = FString::Join(Args, TEXT(" "));
			TArray<FSearchEverywhereResultPtr> Results;
			Model.Search(Query, Results, 20);
			UE_LOG(LogSearchEverywhere, Display, TEXT("Provider snapshot: Assets=%d Actors=%d Actions=%d Settings=%d Console=%d Total=%d Query='%s' Matches=%d"),
				Counts.Assets, Counts.Actors, Counts.Actions, Counts.Settings, Counts.Consoles, Counts.Total(), *Query, Results.Num());
			for (const FSearchEverywhereResultPtr& Result : Results)
			{
				UE_LOG(LogSearchEverywhere, Display, TEXT("Result Kind=%s Title='%s' Identity='%s'"),
					*SearchEverywhereKindToString(Result->Kind), *Result->Title, *Result->DebugIdentity);
			}
		}),
		ECVF_Default);
}

void FSearchEverywhereModule::UnregisterConsoleCommands()
{
	IConsoleManager& ConsoleManager = IConsoleManager::Get();
	IConsoleObject** ConsoleObjects[] = {&OpenConsoleCommand, &CloseConsoleCommand, &DumpConsoleCommand};
	for (IConsoleObject** ConsoleObject : ConsoleObjects)
	{
		if (*ConsoleObject)
		{
			ConsoleManager.UnregisterConsoleObject(*ConsoleObject);
			*ConsoleObject = nullptr;
		}
	}
}

IMPLEMENT_MODULE(FSearchEverywhereModule, SearchEverywhere)
