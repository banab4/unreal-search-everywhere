#include "SearchEverywhereModel.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Editor.h"
#include "EngineUtils.h"
#include "Framework/Commands/InputBindingManager.h"
#include "Framework/Commands/UIAction.h"
#include "Framework/Commands/UICommandInfo.h"
#include "Framework/Commands/UICommandList.h"
#include "Framework/Docking/TabManager.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "ISettingsCategory.h"
#include "ISettingsContainer.h"
#include "ISettingsModule.h"
#include "ISettingsSection.h"
#include "LevelEditor.h"
#include "Modules/ModuleManager.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "ToolMenu.h"
#include "ToolMenuEntry.h"
#include "ToolMenuSection.h"
#include "ToolMenus.h"
#include "Toolkits/FConsoleCommandExecutor.h"
#include "UObject/UnrealType.h"

namespace SearchEverywhere
{
	FString JoinBreadcrumb(const TArray<FString>& Segments)
	{
		return FString::Join(Segments, TEXT(" > "));
	}

	bool VisitGeneratedMenuEntries(
		UToolMenus* ToolMenus,
		UToolMenu* Menu,
		const TArray<FString>& ParentBreadcrumb,
		TFunctionRef<bool(const UToolMenu&, const FToolMenuEntry&, const TArray<FString>&)> Visitor)
	{
		if (!ToolMenus || !Menu)
		{
			return true;
		}

		for (const FToolMenuSection& Section : Menu->Sections)
		{
			for (const FToolMenuEntry& Entry : Section.Blocks)
			{
				if (Entry.IsSubMenu())
				{
					TArray<FString> ChildBreadcrumb = ParentBreadcrumb;
					const FString Label = Entry.Label.Get(FText::GetEmpty()).ToString();
					ChildBreadcrumb.Add(Label.IsEmpty() ? Entry.Name.ToString() : Label);
					if (!VisitGeneratedMenuEntries(ToolMenus, ToolMenus->GenerateSubMenu(Menu, Entry.Name), ChildBreadcrumb, Visitor))
					{
						return false;
					}
				}
				else if (!Visitor(*Menu, Entry, ParentBreadcrumb))
				{
					return false;
				}
			}
		}

		return true;
	}

	class FAssetProvider final : public ISearchEverywhereProvider
	{
	public:
		virtual ESearchEverywhereResultKind GetKind() const override
		{
			return ESearchEverywhereResultKind::Asset;
		}

		virtual void GatherResults(TArray<FSearchEverywhereResultPtr>& OutResults) const override
		{
			FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
			TArray<FAssetData> Assets;
			AssetRegistryModule.Get().GetAssetsByPath(FName(TEXT("/Game")), Assets, true);

			for (const FAssetData& Asset : Assets)
			{
				if (!Asset.IsValid() || Asset.IsRedirector())
				{
					continue;
				}

				const FSoftObjectPath AssetPath = Asset.ToSoftObjectPath();
				const FString AssetName = Asset.AssetName.ToString();
				const FString ClassName = Asset.AssetClassPath.GetAssetName().ToString();
				const FString PackagePath = Asset.PackagePath.ToString();

				FSearchEverywhereResultPtr Result = MakeShared<FSearchEverywhereResult>();
				Result->Kind = ESearchEverywhereResultKind::Asset;
				Result->Title = AssetName;
				Result->Subtitle = FString::Printf(TEXT("%s  ·  %s"), *ClassName, *PackagePath);
				Result->SearchText = FString::Printf(TEXT("%s %s %s"), *AssetName, *ClassName, *PackagePath);
				Result->DebugIdentity = AssetPath.ToString();
				Result->CanExecuteAction = [AssetPath]()
				{
					const FAssetRegistryModule* Module = FModuleManager::GetModulePtr<FAssetRegistryModule>(TEXT("AssetRegistry"));
					return Module && Module->Get().GetAssetByObjectPath(AssetPath).IsValid();
				};
				Result->ExecuteAction = [AssetPath]()
				{
					if (!GEditor)
					{
						return;
					}

					if (UAssetEditorSubsystem* AssetEditorSubsystem = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>())
					{
						AssetEditorSubsystem->OpenEditorForAsset(AssetPath);
					}
				};
				Result->SecondaryAction = [AssetPath]()
				{
					if (!GEditor)
					{
						return;
					}

					const FAssetRegistryModule* Module = FModuleManager::GetModulePtr<FAssetRegistryModule>(TEXT("AssetRegistry"));
					if (!Module)
					{
						return;
					}

					const FAssetData CurrentAsset = Module->Get().GetAssetByObjectPath(AssetPath);
					if (CurrentAsset.IsValid())
					{
						TArray<FAssetData> AssetsToSync;
						AssetsToSync.Add(CurrentAsset);
						GEditor->SyncBrowserToObjects(AssetsToSync);
					}
				};
				OutResults.Add(MoveTemp(Result));
			}
		}
	};

	class FActorProvider final : public ISearchEverywhereProvider
	{
	public:
		virtual ESearchEverywhereResultKind GetKind() const override
		{
			return ESearchEverywhereResultKind::Actor;
		}

		virtual void GatherResults(TArray<FSearchEverywhereResultPtr>& OutResults) const override
		{
			if (!GEditor)
			{
				return;
			}

			UWorld* World = GEditor->GetEditorWorldContext().World();
			if (!World)
			{
				return;
			}

			for (TActorIterator<AActor> It(World); It; ++It)
			{
				AActor* Actor = *It;
				if (!IsValid(Actor) || Actor->IsTemplate() || !GEditor->CanSelectActor(Actor, true, false, false))
				{
					continue;
				}

				const FString Label = Actor->GetActorLabel();
				const FString ObjectName = Actor->GetName();
				const FString ClassName = Actor->GetClass()->GetName();
				const FString LevelName = Actor->GetLevel() ? Actor->GetLevel()->GetOuter()->GetName() : FString();
				const TWeakObjectPtr<AActor> WeakActor(Actor);

				FSearchEverywhereResultPtr Result = MakeShared<FSearchEverywhereResult>();
				Result->Kind = ESearchEverywhereResultKind::Actor;
				Result->Title = Label;
				Result->Subtitle = FString::Printf(TEXT("%s  ·  %s"), *ClassName, *LevelName);
				Result->SearchText = FString::Printf(TEXT("%s %s %s"), *Label, *ObjectName, *ClassName);
				Result->DebugIdentity = Actor->GetPathName();
				Result->CanExecuteAction = [WeakActor]()
				{
					return WeakActor.IsValid() && GEditor != nullptr;
				};
				Result->ExecuteAction = [WeakActor]()
				{
					AActor* CurrentActor = WeakActor.Get();
					if (!CurrentActor || !GEditor)
					{
						return;
					}

					GEditor->SelectNone(false, true, false);
					GEditor->SelectActor(CurrentActor, true, true, true);
					GEditor->MoveViewportCamerasToActor(*CurrentActor, true);
				};
				OutResults.Add(MoveTemp(Result));
			}
		}
	};

	class FSettingsProvider final : public ISearchEverywhereProvider
	{
	public:
		virtual ESearchEverywhereResultKind GetKind() const override
		{
			return ESearchEverywhereResultKind::Settings;
		}

		virtual void GatherResults(TArray<FSearchEverywhereResultPtr>& OutResults) const override
		{
			ISettingsModule& SettingsModule = FModuleManager::LoadModuleChecked<ISettingsModule>(TEXT("Settings"));
			const FName ContainerNames[] = {FName(TEXT("Editor")), FName(TEXT("Project"))};

			for (const FName ContainerName : ContainerNames)
			{
				const TSharedPtr<ISettingsContainer> Container = SettingsModule.GetContainer(ContainerName);
				if (!Container.IsValid())
				{
					continue;
				}

				TArray<TSharedPtr<ISettingsCategory>> Categories;
				Container->GetCategories(Categories);
				for (const TSharedPtr<ISettingsCategory>& Category : Categories)
				{
					if (!Category.IsValid())
					{
						continue;
					}

					TArray<TSharedPtr<ISettingsSection>> Sections;
					Category->GetSections(Sections);
					for (const TSharedPtr<ISettingsSection>& Section : Sections)
					{
						if (!Section.IsValid())
						{
							continue;
						}

						const TWeakObjectPtr<UObject> SettingsObject = Section->GetSettingsObject();
						if (!SettingsObject.IsValid())
						{
							continue;
						}

						const FName CategoryName = Category->GetName();
						const FName SectionName = Section->GetName();
						const FString ContainerDisplayName = Container->GetDisplayName().ToString();
						const FString CategoryDisplayName = Category->GetDisplayName().ToString();
						const FString SectionDisplayName = Section->GetDisplayName().ToString();
						const FString SectionDescription = Section->GetDescription().ToString();
						const FString ClassName = SettingsObject->GetClass()->GetName();

						for (TFieldIterator<FProperty> PropertyIt(SettingsObject->GetClass()); PropertyIt; ++PropertyIt)
						{
							const FProperty* Property = *PropertyIt;
							if (!Property->HasAnyPropertyFlags(CPF_Edit) || Property->HasAnyPropertyFlags(CPF_Deprecated))
							{
								continue;
							}

							const FString PropertyDisplayName = Property->GetDisplayNameText().ToString();
							if (PropertyDisplayName.IsEmpty())
							{
								continue;
							}

							const FString PropertyName = Property->GetName();
							const FString PropertyToolTip = Property->GetToolTipText().ToString();
							const FString PropertyCategory = Property->GetMetaData(TEXT("Category"));
							FSearchEverywhereResultPtr Result = MakeShared<FSearchEverywhereResult>();
							Result->Kind = ESearchEverywhereResultKind::Settings;
							Result->Title = PropertyDisplayName;
							Result->Subtitle = JoinBreadcrumb({ContainerDisplayName, CategoryDisplayName, SectionDisplayName});
							Result->SearchText = FString::Printf(
								TEXT("%s %s %s %s %s %s %s %s %s"),
								*PropertyDisplayName,
								*PropertyName,
								*PropertyToolTip,
								*PropertyCategory,
								*ContainerDisplayName,
								*CategoryDisplayName,
								*SectionDisplayName,
								*SectionDescription,
								*ClassName);
							Result->DebugIdentity = FString::Printf(
								TEXT("Settings:%s.%s.%s.%s"),
								*ContainerName.ToString(),
								*CategoryName.ToString(),
								*SectionName.ToString(),
								*PropertyName);
							Result->CanExecuteAction = [SettingsObject]()
							{
								return SettingsObject.IsValid() && FModuleManager::GetModulePtr<ISettingsModule>(TEXT("Settings")) != nullptr;
							};
							Result->ExecuteAction = [ContainerName, CategoryName, SectionName]()
							{
								if (ISettingsModule* Module = FModuleManager::GetModulePtr<ISettingsModule>(TEXT("Settings")))
								{
									Module->ShowViewer(ContainerName, CategoryName, SectionName);
								}
							};
							OutResults.Add(MoveTemp(Result));
						}
					}
				}
			}
		}
	};

	class FActionProvider final : public ISearchEverywhereProvider
	{
	public:
		virtual ESearchEverywhereResultKind GetKind() const override
		{
			return ESearchEverywhereResultKind::Action;
		}

		virtual void GatherResults(TArray<FSearchEverywhereResultPtr>& OutResults) const override
		{
			FLevelEditorModule& LevelEditorModule = FModuleManager::LoadModuleChecked<FLevelEditorModule>(TEXT("LevelEditor"));
			TSharedRef<FUICommandList> CommandList = LevelEditorModule.GetGlobalLevelEditorActions();
			TArray<TSharedPtr<FBindingContext>> Contexts;
			FInputBindingManager::Get().GetKnownInputContexts(Contexts);
			TSet<FString> SeenCommands;
			TSet<FString> SeenPresentations;

			for (const TSharedPtr<FBindingContext>& Context : Contexts)
			{
				if (!Context.IsValid())
				{
					continue;
				}

				TArray<TSharedPtr<FUICommandInfo>> CommandInfos;
				FInputBindingManager::Get().GetCommandInfosFromContext(Context->GetContextName(), CommandInfos);
				for (const TSharedPtr<FUICommandInfo>& CommandInfo : CommandInfos)
				{
					if (!CommandInfo.IsValid() || CommandInfo->GetBindingContext() == FName(TEXT("SearchEverywhere")))
					{
						continue;
					}

					if (!CommandList->GetActionForCommand(CommandInfo) || !CommandList->CanExecuteAction(CommandInfo.ToSharedRef()))
					{
						continue;
					}

					const FString Identity = FString::Printf(TEXT("%s.%s"), *CommandInfo->GetBindingContext().ToString(), *CommandInfo->GetCommandName().ToString());
					if (SeenCommands.Contains(Identity))
					{
						continue;
					}
					SeenCommands.Add(Identity);

					const FString Label = CommandInfo->GetLabel().ToString();
					if (Label.IsEmpty())
					{
						continue;
					}

					const FString Description = CommandInfo->GetDescription().ToString();
					const FString Chord = CommandInfo->GetFirstValidChord()->GetInputText(false).ToString();
					const FString ContextName = CommandInfo->GetBindingContext().ToString();
					TArray<FString> BreadcrumbSegments = {TEXT("Editor Actions")};
					TArray<FString> ContextSegments;
					TSet<FName> VisitedContexts;
					TSharedPtr<FBindingContext> CurrentContext = Context;
					while (CurrentContext.IsValid() && !VisitedContexts.Contains(CurrentContext->GetContextName()))
					{
						VisitedContexts.Add(CurrentContext->GetContextName());
						const FString ContextLabel = CurrentContext->GetContextDesc().ToString();
						ContextSegments.Insert(ContextLabel.IsEmpty() ? CurrentContext->GetContextName().ToString() : ContextLabel, 0);
						CurrentContext = FInputBindingManager::Get().GetContextByName(CurrentContext->GetContextParent());
					}
					BreadcrumbSegments.Append(ContextSegments);
					const FString Breadcrumb = JoinBreadcrumb(BreadcrumbSegments);
					const TWeakPtr<FUICommandList> WeakCommandList(CommandList);
					const TWeakPtr<FUICommandInfo> WeakCommandInfo(CommandInfo);

					FSearchEverywhereResultPtr Result = MakeShared<FSearchEverywhereResult>();
					Result->Kind = ESearchEverywhereResultKind::Action;
					Result->Title = Label;
					Result->Subtitle = Breadcrumb;
					Result->SearchText = FString::Printf(TEXT("%s %s %s %s %s %s"), *Label, *Description, *ContextName, *CommandInfo->GetCommandName().ToString(), *Chord, *Breadcrumb);
					Result->DebugIdentity = Identity;
					Result->CanExecuteAction = [WeakCommandList, WeakCommandInfo]()
					{
						const TSharedPtr<FUICommandList> PinnedList = WeakCommandList.Pin();
						const TSharedPtr<FUICommandInfo> PinnedInfo = WeakCommandInfo.Pin();
						return PinnedList.IsValid() && PinnedInfo.IsValid() && PinnedList->CanExecuteAction(PinnedInfo.ToSharedRef());
					};
					Result->ExecuteAction = [WeakCommandList, WeakCommandInfo]()
					{
						const TSharedPtr<FUICommandList> PinnedList = WeakCommandList.Pin();
						const TSharedPtr<FUICommandInfo> PinnedInfo = WeakCommandInfo.Pin();
						if (PinnedList.IsValid() && PinnedInfo.IsValid())
						{
							PinnedList->TryExecuteAction(PinnedInfo.ToSharedRef());
						}
					};
					SeenPresentations.Add((Label + TEXT("|") + Description).ToLower());
					OutResults.Add(MoveTemp(Result));
				}
			}

			UToolMenus* ToolMenus = UToolMenus::Get();
			if (!ToolMenus)
			{
				return;
			}

			const TSharedPtr<FExtender> Extenders = LevelEditorModule.GetMenuExtensibilityManager()->GetAllExtenders();
			const FToolMenuContext MenuContext(CommandList, Extenders);
			UToolMenu* GeneratedMainMenu = ToolMenus->GenerateMenu(FName(TEXT("LevelEditor.MainMenu")), MenuContext);
			VisitGeneratedMenuEntries(
				ToolMenus,
				GeneratedMainMenu,
				TArray<FString>(),
				[&OutResults, &SeenCommands, &SeenPresentations](const UToolMenu& Menu, const FToolMenuEntry& Entry, const TArray<FString>& BreadcrumbSegments)
					{
						if (Entry.Visibility.IsSet() && Entry.Visibility.Get() != EVisibility::Visible)
						{
							return true;
						}

						TSharedPtr<const FUICommandList> OwningCommandList;
						const FUIAction* Action = Entry.GetActionForCommand(Menu.Context, OwningCommandList);
						if (!Action || !Action->IsBound() || !Action->CanExecute() || Action->IsVisible() != EVisibility::Visible)
						{
							return true;
						}

						const FString Label = Entry.Label.Get(FText::GetEmpty()).ToString();
						if (Label.IsEmpty())
						{
							return true;
						}

						const FString ToolTip = Entry.ToolTip.Get(FText::GetEmpty()).ToString();
						const FString PresentationKey = (Label + TEXT("|") + ToolTip).ToLower();
						if (SeenPresentations.Contains(PresentationKey))
						{
							return true;
						}

						const FString MenuName = Menu.GetMenuName().ToString();
						const FString Identity = FString::Printf(TEXT("Menu:%s.%s"), *MenuName, *Entry.Name.ToString());
						if (SeenCommands.Contains(Identity))
						{
							return true;
						}

						SeenCommands.Add(Identity);
						SeenPresentations.Add(PresentationKey);
						const FString BindingLabel = Entry.InputBindingLabel.Get(FText::GetEmpty()).ToString();
						const FUIAction MenuAction = *Action;
						FSearchEverywhereResultPtr Result = MakeShared<FSearchEverywhereResult>();
						Result->Kind = ESearchEverywhereResultKind::Action;
						Result->Title = Label;
						Result->Subtitle = BreadcrumbSegments.IsEmpty() ? TEXT("Main Menu") : JoinBreadcrumb(BreadcrumbSegments);
						Result->SearchText = FString::Printf(TEXT("%s %s %s %s %s %s"), *Label, *ToolTip, *MenuName, *Entry.Name.ToString(), *BindingLabel, *Result->Subtitle);
						Result->DebugIdentity = Identity;
						Result->CanExecuteAction = [MenuAction]()
						{
							return MenuAction.IsBound() && MenuAction.CanExecute() && MenuAction.IsVisible() == EVisibility::Visible;
						};
						Result->ExecuteAction = [MenuAction]()
						{
							MenuAction.Execute();
						};
						OutResults.Add(MoveTemp(Result));
						return true;
					});

			const TSharedRef<FGlobalTabmanager> GlobalTabManager = FGlobalTabmanager::Get();
			for (const TWeakPtr<FTabSpawnerEntry>& WeakSpawner : GlobalTabManager->CollectSpawners())
			{
				const TSharedPtr<FTabSpawnerEntry> Spawner = WeakSpawner.Pin();
				if (!Spawner.IsValid() || Spawner->IsHidden())
				{
					continue;
				}

				const FUIAction TabAction = GlobalTabManager->GetUIActionForTabSpawnerMenuEntry(Spawner);
				if (!TabAction.IsBound() || !TabAction.CanExecute() || TabAction.IsVisible() != EVisibility::Visible)
				{
					continue;
				}

				const FString Label = Spawner->GetDisplayName().ToString();
				if (Label.IsEmpty())
				{
					continue;
				}

				const FString ToolTip = Spawner->GetTooltipText().ToString();
				const FString PresentationKey = (Label + TEXT("|") + ToolTip).ToLower();
				if (SeenPresentations.Contains(PresentationKey))
				{
					continue;
				}

				const FString TabType = Spawner->GetTabType().ToString();
				const FString Identity = FString::Printf(TEXT("TabSpawner:%s"), *TabType);
				if (SeenCommands.Contains(Identity))
				{
					continue;
				}

				SeenCommands.Add(Identity);
				SeenPresentations.Add(PresentationKey);
				TArray<FString> BreadcrumbSegments = {TEXT("Editor"), TEXT("Tabs")};
				TArray<FString> WorkspaceSegments;
				for (TSharedPtr<FWorkspaceItem> Parent = Spawner->GetParent(); Parent.IsValid(); Parent = Parent->GetParent())
				{
					const FString ParentLabel = Parent->GetDisplayName().ToString();
					if (!ParentLabel.IsEmpty())
					{
						WorkspaceSegments.Insert(ParentLabel, 0);
					}
				}
				BreadcrumbSegments.Append(WorkspaceSegments);
				FSearchEverywhereResultPtr Result = MakeShared<FSearchEverywhereResult>();
				Result->Kind = ESearchEverywhereResultKind::Action;
				Result->Title = Label;
				Result->Subtitle = JoinBreadcrumb(BreadcrumbSegments);
				Result->SearchText = FString::Printf(TEXT("%s %s %s %s"), *Label, *ToolTip, *TabType, *Result->Subtitle);
				Result->DebugIdentity = Identity;
				Result->CanExecuteAction = [TabAction]()
				{
					return TabAction.IsBound() && TabAction.CanExecute() && TabAction.IsVisible() == EVisibility::Visible;
				};
				Result->ExecuteAction = [TabAction]()
				{
					TabAction.Execute();
				};
				OutResults.Add(MoveTemp(Result));
			}
		}
	};

	class FConsoleProvider final : public ISearchEverywhereProvider
	{
	public:
		virtual ESearchEverywhereResultKind GetKind() const override
		{
			return ESearchEverywhereResultKind::Console;
		}

		virtual void GatherResults(TArray<FSearchEverywhereResultPtr>& OutResults) const override
		{
			TArray<FConsoleSuggestion> Suggestions;
			IConsoleManager& ConsoleManager = IConsoleManager::Get();
			ConsoleManager.ForEachConsoleObjectThatStartsWith(
				FConsoleObjectVisitor::CreateLambda([&Suggestions](const TCHAR* Name, IConsoleObject* ConsoleObject)
				{
					if (ConsoleObject && ConsoleObject->IsEnabled() && !ConsoleObject->IsShadowObject() && !ConsoleObject->IsDeprecated())
					{
						Suggestions.Emplace(Name, ConsoleObject->GetDetailedHelp().ToString());
					}
				}));

			FConsoleCommandExecutor Executor;
			Executor.GetSuggestedCompletions(TEXT(""), Suggestions);

			TSet<FString> SeenNames;
			for (const FConsoleSuggestion& Suggestion : Suggestions)
			{
				FString CommandLine = Suggestion.Name;
				CommandLine.TrimStartAndEndInline();
				const FString NormalizedName = CommandLine.ToLower();
				if (CommandLine.IsEmpty() || SeenNames.Contains(NormalizedName))
				{
					continue;
				}
				SeenNames.Add(NormalizedName);

				const TCHAR* ParseCursor = *CommandLine;
				const FString ObjectName = FParse::Token(ParseCursor, false);
				IConsoleObject* ConsoleObject = ConsoleManager.FindConsoleObject(*ObjectName, false);
				if (ConsoleObject && !ConsoleObject->IsEnabled())
				{
					continue;
				}

				const IConsoleVariable* ConsoleVariable = ConsoleObject ? ConsoleObject->AsVariable() : nullptr;
				FString Help = Suggestion.Help;
				Help.ReplaceInline(TEXT("\r"), TEXT(" "));
				Help.ReplaceInline(TEXT("\n"), TEXT(" "));
				Help.TrimStartAndEndInline();
				const FString TypeDescription = ConsoleVariable
					? FString::Printf(TEXT("CVar = %s"), *ConsoleVariable->GetString())
					: TEXT("Command");

				FSearchEverywhereResultPtr Result = MakeShared<FSearchEverywhereResult>();
				Result->Kind = ESearchEverywhereResultKind::Console;
				Result->Title = CommandLine;
				Result->Subtitle = Help.IsEmpty()
					? TypeDescription
					: FString::Printf(TEXT("%s  ·  %s"), *TypeDescription, *Help);
				Result->SearchText = FString::Printf(TEXT("%s %s %s"), *CommandLine, *TypeDescription, *Help);
				Result->DebugIdentity = FString::Printf(TEXT("Console:%s"), *CommandLine);
				Result->CanExecuteAction = [ObjectName, bHadConsoleObject = ConsoleObject != nullptr]()
				{
					if (!bHadConsoleObject)
					{
						return true;
					}
					const IConsoleObject* CurrentObject = IConsoleManager::Get().FindConsoleObject(*ObjectName, false);
					return CurrentObject && CurrentObject->IsEnabled();
				};
				Result->ExecuteAction = [CommandLine]()
				{
					FConsoleCommandExecutor CommandExecutor;
					CommandExecutor.Exec(*CommandLine);
				};
				OutResults.Add(MoveTemp(Result));
			}
		}
	};

	int32 ScoreToken(const FString& NormalizedTitle, const FString& NormalizedSearchText, const FString& Token)
	{
		if (NormalizedTitle == Token)
		{
			return 1000;
		}
		if (NormalizedTitle.StartsWith(Token))
		{
			return 700;
		}
		if (NormalizedTitle.Contains(Token))
		{
			return 500;
		}
		if (NormalizedSearchText.Contains(Token))
		{
			return 250;
		}
		return INDEX_NONE;
	}
}

FSearchEverywhereModel::FSearchEverywhereModel()
{
	Providers.Add(MakeUnique<SearchEverywhere::FAssetProvider>());
	Providers.Add(MakeUnique<SearchEverywhere::FActionProvider>());
	Providers.Add(MakeUnique<SearchEverywhere::FSettingsProvider>());
	Providers.Add(MakeUnique<SearchEverywhere::FConsoleProvider>());
	Providers.Add(MakeUnique<SearchEverywhere::FActorProvider>());
}

void FSearchEverywhereModel::Refresh()
{
	AllResults.Reset();
	for (const TUniquePtr<ISearchEverywhereProvider>& Provider : Providers)
	{
		Provider->GatherResults(AllResults);
	}
}

void FSearchEverywhereModel::Search(
	const FString& Query,
	TArray<FSearchEverywhereResultPtr>& OutResults,
	const int32 MaxResults,
	const TOptional<ESearchEverywhereResultKind> KindFilter) const
{
	struct FScoredResult
	{
		FSearchEverywhereResultPtr Result;
		int32 Score = 0;
	};

	TArray<FString> Tokens;
	Query.ToLower().ParseIntoArrayWS(Tokens);
	TArray<FScoredResult> ScoredResults;

	for (const FSearchEverywhereResultPtr& Result : AllResults)
	{
		if (!Result.IsValid() || !Result->CanExecute() || (KindFilter.IsSet() && Result->Kind != KindFilter.GetValue()))
		{
			continue;
		}

		const FString NormalizedTitle = Result->Title.ToLower();
		const FString NormalizedSearchText = Result->SearchText.ToLower();
		int32 Score = 0;
		bool bMatches = true;
		for (const FString& Token : Tokens)
		{
			const int32 TokenScore = SearchEverywhere::ScoreToken(NormalizedTitle, NormalizedSearchText, Token);
			if (TokenScore == INDEX_NONE)
			{
				bMatches = false;
				break;
			}
			Score += TokenScore;
		}

		if (bMatches)
		{
			Score -= FMath::Min(Result->Title.Len(), 100);
			ScoredResults.Add({Result, Score});
		}
	}

	ScoredResults.Sort([](const FScoredResult& Left, const FScoredResult& Right)
	{
		if (Left.Score != Right.Score)
		{
			return Left.Score > Right.Score;
		}
		if (Left.Result->Kind != Right.Result->Kind)
		{
			return static_cast<uint8>(Left.Result->Kind) < static_cast<uint8>(Right.Result->Kind);
		}
		return Left.Result->Title < Right.Result->Title;
	});

	OutResults.Reset();
	const int32 ResultCount = FMath::Min(MaxResults, ScoredResults.Num());
	OutResults.Reserve(ResultCount);
	for (int32 Index = 0; Index < ResultCount; ++Index)
	{
		OutResults.Add(ScoredResults[Index].Result);
	}
}

FSearchEverywhereResultCounts FSearchEverywhereModel::GetCounts() const
{
	FSearchEverywhereResultCounts Counts;
	for (const FSearchEverywhereResultPtr& Result : AllResults)
	{
		if (!Result.IsValid())
		{
			continue;
		}

		switch (Result->Kind)
		{
		case ESearchEverywhereResultKind::Asset:
			++Counts.Assets;
			break;
		case ESearchEverywhereResultKind::Actor:
			++Counts.Actors;
			break;
		case ESearchEverywhereResultKind::Action:
			++Counts.Actions;
			break;
		case ESearchEverywhereResultKind::Settings:
			++Counts.Settings;
			break;
		case ESearchEverywhereResultKind::Console:
			++Counts.Consoles;
			break;
		}
	}
	return Counts;
}
