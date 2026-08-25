#include "SSearchEverywhere.h"

#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Styling/AppStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSegmentedControl.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/STableRow.h"

#define LOCTEXT_NAMESPACE "SSearchEverywhere"

namespace SearchEverywhere
{
	// Search once after typing settles instead of rescanning every result per character.
	constexpr float SearchDebounceSeconds = 0.06f;
}

class SSearchEverywhereResultsList final : public SListView<FSearchEverywhereResultPtr>
{
public:
	using Super = SListView<FSearchEverywhereResultPtr>;

	void Construct(const FArguments& InArgs)
	{
		Super::Construct(InArgs);
	}

	int32 GetVisibleItemCount() const
	{
		return FMath::Max(1, FMath::TruncToInt(GetNumLiveWidgets()));
	}
};

FText SSearchEverywhere::GetTabLabel(const ETab Tab)
{
	switch (Tab)
	{
	case ETab::All:
		return LOCTEXT("AllTab", "All");
	case ETab::Asset:
		return LOCTEXT("AssetTab", "Asset");
	case ETab::Actions:
		return LOCTEXT("ActionsTab", "Actions");
	case ETab::Settings:
		return LOCTEXT("SettingsTab", "Settings");
	case ETab::Console:
		return LOCTEXT("ConsoleTab", "Console");
	case ETab::LevelActor:
		return LOCTEXT("LevelActorTab", "Level Actor");
	default:
		return FText::GetEmpty();
	}
}

FName SSearchEverywhere::GetResultIconName(const ESearchEverywhereResultKind Kind)
{
	switch (Kind)
	{
	case ESearchEverywhereResultKind::Asset:
		return TEXT("ContentBrowser.ColumnViewAssetIcon");
	case ESearchEverywhereResultKind::Action:
		return TEXT("Icons.Tools");
	case ESearchEverywhereResultKind::Settings:
		return TEXT("Icons.Settings");
	case ESearchEverywhereResultKind::Console:
		return TEXT("MainFrame.BrowseCVars");
	case ESearchEverywhereResultKind::Actor:
		return TEXT("Icons.PlaceActors");
	default:
		return NAME_None;
	}
}

FSlateColor SSearchEverywhere::GetResultIconColor(const ESearchEverywhereResultKind Kind)
{
	switch (Kind)
	{
	case ESearchEverywhereResultKind::Asset:
		return FLinearColor(0.25f, 0.72f, 1.0f);
	case ESearchEverywhereResultKind::Action:
		return FLinearColor(1.0f, 0.68f, 0.2f);
	case ESearchEverywhereResultKind::Settings:
		return FLinearColor(0.72f, 0.52f, 1.0f);
	case ESearchEverywhereResultKind::Console:
		return FLinearColor(0.35f, 0.9f, 0.55f);
	case ESearchEverywhereResultKind::Actor:
		return FLinearColor(0.3f, 0.82f, 0.9f);
	default:
		return FSlateColor::UseForeground();
	}
}

void SSearchEverywhere::Construct(const FArguments& InArgs)
{
	OnRequestClose = InArgs._OnRequestClose;
	OnRequestExecute = InArgs._OnRequestExecute;
	CurrentQuery = InArgs._InitialQuery;
	Model = MakeShared<FSearchEverywhereModel>();
	Model->Refresh();
	RefreshResults();

	ChildSlot
	[
		SNew(SBorder)
		.Padding(12.0f)
		.BorderBackgroundColor(FLinearColor(0.025f, 0.03f, 0.04f, 0.98f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 0.0f, 0.0f, 10.0f)
			[
				SAssignNew(TabControl, SSegmentedControl<ETab>)
				.Value(ActiveTab)
				.OnValueChanged(this, &SSearchEverywhere::HandleTabChanged)
				.UniformPadding(FMargin(18.0f, 5.0f))

				+ SSegmentedControl<ETab>::Slot(ETab::All)
				.Text(GetTabLabel(ETab::All))

				+ SSegmentedControl<ETab>::Slot(ETab::Asset)
				.Text(GetTabLabel(ETab::Asset))

				+ SSegmentedControl<ETab>::Slot(ETab::Actions)
				.Text(GetTabLabel(ETab::Actions))

				+ SSegmentedControl<ETab>::Slot(ETab::Settings)
				.Text(GetTabLabel(ETab::Settings))

				+ SSegmentedControl<ETab>::Slot(ETab::Console)
				.Text(GetTabLabel(ETab::Console))

				+ SSegmentedControl<ETab>::Slot(ETab::LevelActor)
				.Text(GetTabLabel(ETab::LevelActor))
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 0.0f, 0.0f, 10.0f)
			[
				SAssignNew(SearchBox, SEditableTextBox)
				.HintText(LOCTEXT("SearchHint", "Search assets, actions, settings, console commands, and level actors"))
				.Text(FText::FromString(CurrentQuery))
				.SelectAllTextWhenFocused(false)
				.OnTextChanged(this, &SSearchEverywhere::HandleQueryChanged)
				.OnKeyDownHandler(this, &SSearchEverywhere::HandleSearchKeyDown)
			]
			+ SVerticalBox::Slot()
			.FillHeight(1.0f)
			[
				SAssignNew(ResultsList, SSearchEverywhereResultsList)
				.ListItemsSource(&FilteredResults)
				.SelectionMode(ESelectionMode::Single)
				.OnGenerateRow(this, &SSearchEverywhere::GenerateResultRow)
				.OnMouseButtonDoubleClick(this, &SSearchEverywhere::HandleResultDoubleClicked)
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(2.0f, 8.0f, 2.0f, 0.0f)
			[
				SNew(STextBlock)
				.Text(this, &SSearchEverywhere::GetStatusText)
				.ColorAndOpacity(FSlateColor(FLinearColor(0.55f, 0.6f, 0.68f)))
			]
		]
	];

	if (FilteredResults.Num() > 0)
	{
		ResultsList->SetSelection(FilteredResults[0]);
	}
}

SSearchEverywhere::ETab SSearchEverywhere::GetDisplayedTab() const
{
	return TabControl.IsValid() ? TabControl->GetValue() : ActiveTab;
}

FReply SSearchEverywhere::OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent)
{
	if (KeyEvent.GetKey() == EKeys::Tab
		&& !KeyEvent.IsControlDown()
		&& !KeyEvent.IsAltDown()
		&& !KeyEvent.IsCommandDown())
	{
		// The tab change refreshes on its own, so only adopt the pending query and let it search once.
		ConsumePendingQuery();
		CycleTab(KeyEvent.IsShiftDown() ? -1 : 1);
		return FReply::Handled();
	}
	if ((KeyEvent.GetKey() == EKeys::PageUp || KeyEvent.GetKey() == EKeys::PageDown)
		&& !KeyEvent.IsShiftDown()
		&& !KeyEvent.IsControlDown()
		&& !KeyEvent.IsAltDown()
		&& !KeyEvent.IsCommandDown())
	{
		FlushPendingSearch();
		MoveSelectionByPage(KeyEvent.GetKey() == EKeys::PageDown ? 1 : -1);
		return FReply::Handled();
	}

	return SCompoundWidget::OnPreviewKeyDown(Geometry, KeyEvent);
}

void SSearchEverywhere::FocusSearchBox() const
{
	if (SearchBox.IsValid())
	{
		FSlateApplication::Get().SetKeyboardFocus(SearchBox, EFocusCause::SetDirectly);
	}
}

void SSearchEverywhere::FocusResultsList() const
{
	if (ResultsList.IsValid())
	{
		FSlateApplication::Get().SetKeyboardFocus(ResultsList, EFocusCause::SetDirectly);
	}
}

int32 SSearchEverywhere::GetSelectedResultIndex() const
{
	if (!ResultsList.IsValid() || ResultsList->GetSelectedItems().IsEmpty())
	{
		return INDEX_NONE;
	}

	return FilteredResults.IndexOfByKey(ResultsList->GetSelectedItems()[0]);
}

void SSearchEverywhere::SetQuery(const FString& Query)
{
	if (SearchBox.IsValid())
	{
		// SetText routes through HandleQueryChanged and schedules the debounce, which is consumed right below.
		SearchBox->SetText(FText::FromString(Query));
	}

	PendingQuery = Query;
	bHasPendingQuery = true;
	FlushPendingSearch();
}

void SSearchEverywhere::RefreshResults()
{
	Model->Search(CurrentQuery, FilteredResults, 100, GetKindFilter());
	if (ResultsList.IsValid())
	{
		ResultsList->RequestListRefresh();
		if (FilteredResults.Num() > 0)
		{
			ResultsList->SetSelection(FilteredResults[0]);
		}
		else
		{
			ResultsList->ClearSelection();
		}
	}
}

void SSearchEverywhere::HandleTabChanged(const ETab NewTab)
{
	ActiveTab = NewTab;
	if (TabControl.IsValid() && TabControl->GetValue() != NewTab)
	{
		TabControl->SetValue(NewTab);
	}
	RefreshResults();
	FocusSearchBox();
}

void SSearchEverywhere::CycleTab(const int32 Delta)
{
	static constexpr ETab Tabs[] =
	{
		ETab::All,
		ETab::Asset,
		ETab::Actions,
		ETab::Settings,
		ETab::Console,
		ETab::LevelActor
	};

	int32 CurrentIndex = 0;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Tabs); ++Index)
	{
		if (Tabs[Index] == ActiveTab)
		{
			CurrentIndex = Index;
			break;
		}
	}

	const int32 NextIndex = (CurrentIndex + Delta + UE_ARRAY_COUNT(Tabs)) % UE_ARRAY_COUNT(Tabs);
	HandleTabChanged(Tabs[NextIndex]);
}

TOptional<ESearchEverywhereResultKind> SSearchEverywhere::GetKindFilter() const
{
	switch (ActiveTab)
	{
	case ETab::Asset:
		return ESearchEverywhereResultKind::Asset;
	case ETab::Actions:
		return ESearchEverywhereResultKind::Action;
	case ETab::Settings:
		return ESearchEverywhereResultKind::Settings;
	case ETab::Console:
		return ESearchEverywhereResultKind::Console;
	case ETab::LevelActor:
		return ESearchEverywhereResultKind::Actor;
	case ETab::All:
	default:
		return TOptional<ESearchEverywhereResultKind>();
	}
}

bool SSearchEverywhere::ConsumePendingQuery()
{
	if (SearchDebounceHandle.IsValid())
	{
		UnRegisterActiveTimer(SearchDebounceHandle.ToSharedRef());
		SearchDebounceHandle.Reset();
	}

	if (!bHasPendingQuery)
	{
		return false;
	}

	bHasPendingQuery = false;
	CurrentQuery = PendingQuery;
	return true;
}

void SSearchEverywhere::FlushPendingSearch()
{
	if (ConsumePendingQuery())
	{
		RefreshResults();
	}
}

EActiveTimerReturnType SSearchEverywhere::HandleSearchDebounceElapsed(const double CurrentTime, const float DeltaTime)
{
	SearchDebounceHandle.Reset();
	if (bHasPendingQuery)
	{
		bHasPendingQuery = false;
		CurrentQuery = PendingQuery;
		RefreshResults();
	}
	return EActiveTimerReturnType::Stop;
}

void SSearchEverywhere::HandleQueryChanged(const FText& NewText)
{
	PendingQuery = NewText.ToString();
	bHasPendingQuery = true;

	if (SearchDebounceHandle.IsValid())
	{
		UnRegisterActiveTimer(SearchDebounceHandle.ToSharedRef());
	}
	SearchDebounceHandle = RegisterActiveTimer(
		SearchEverywhere::SearchDebounceSeconds,
		FWidgetActiveTimerDelegate::CreateSP(this, &SSearchEverywhere::HandleSearchDebounceElapsed));
}

FReply SSearchEverywhere::HandleSearchKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent)
{
	if (KeyEvent.GetKey() == EKeys::Escape)
	{
		OnRequestClose.ExecuteIfBound();
		return FReply::Handled();
	}
	if (KeyEvent.GetKey() == EKeys::Down)
	{
		FlushPendingSearch();
		MoveSelection(1);
		return FReply::Handled();
	}
	if (KeyEvent.GetKey() == EKeys::Up)
	{
		FlushPendingSearch();
		MoveSelection(-1);
		return FReply::Handled();
	}
	if (KeyEvent.GetKey() == EKeys::Enter)
	{
		FlushPendingSearch();
		ExecuteSelected(KeyEvent.IsShiftDown());
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

TSharedRef<ITableRow> SSearchEverywhere::GenerateResultRow(FSearchEverywhereResultPtr Result, const TSharedRef<STableViewBase>& OwnerTable) const
{
	return SNew(STableRow<FSearchEverywhereResultPtr>, OwnerTable)
		.Padding(FMargin(4.0f, 3.0f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(2.0f, 0.0f, 9.0f, 0.0f)
			[
				SNew(SBox)
				.WidthOverride(18.0f)
				.HeightOverride(18.0f)
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Center)
				[
					SNew(SImage)
					.Image(FAppStyle::GetBrush(GetResultIconName(Result->Kind)))
					.ColorAndOpacity(GetResultIconColor(Result->Kind))
					.ToolTipText(FText::FromString(SearchEverywhereKindToString(Result->Kind)))
				]
			]
			+ SHorizontalBox::Slot()
			.FillWidth(1.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(STextBlock)
					.Text(FText::FromString(Result->Title))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(STextBlock)
					.Text(FText::FromString(Result->Subtitle))
					.ColorAndOpacity(FSlateColor(FLinearColor(0.55f, 0.6f, 0.68f)))
				]
			]
		];
}

void SSearchEverywhere::HandleResultDoubleClicked(FSearchEverywhereResultPtr Result)
{
	if (Result.IsValid())
	{
		if (OnRequestExecute.IsBound())
		{
			OnRequestExecute.Execute(Result, false);
		}
		else
		{
			OnRequestClose.ExecuteIfBound();
			Result->Execute();
		}
	}
}

void SSearchEverywhere::MoveSelection(const int32 Delta, const bool bWrap)
{
	if (!ResultsList.IsValid() || FilteredResults.IsEmpty())
	{
		return;
	}

	const FSearchEverywhereResultPtr Selected = ResultsList->GetSelectedItems().Num() > 0
		? ResultsList->GetSelectedItems()[0]
		: nullptr;
	int32 Index = FilteredResults.IndexOfByKey(Selected);
	if (Index == INDEX_NONE)
	{
		Index = 0;
	}
	else if (bWrap)
	{
		Index = (Index + Delta + FilteredResults.Num()) % FilteredResults.Num();
	}
	else
	{
		Index = FMath::Clamp(Index + Delta, 0, FilteredResults.Num() - 1);
	}

	ResultsList->SetSelection(FilteredResults[Index]);
	ResultsList->RequestScrollIntoView(FilteredResults[Index]);
}

void SSearchEverywhere::MoveSelectionByPage(const int32 Direction)
{
	if (!ResultsList.IsValid())
	{
		return;
	}

	const int32 PageSize = ResultsList->GetVisibleItemCount();
	MoveSelection(Direction * PageSize, false);
}

void SSearchEverywhere::ExecuteSelected(const bool bSecondary)
{
	if (!ResultsList.IsValid())
	{
		return;
	}

	const TArray<FSearchEverywhereResultPtr> SelectedItems = ResultsList->GetSelectedItems();
	if (SelectedItems.IsEmpty() || !SelectedItems[0].IsValid())
	{
		return;
	}

	const FSearchEverywhereResultPtr Selected = SelectedItems[0];
	if (OnRequestExecute.IsBound())
	{
		OnRequestExecute.Execute(Selected, bSecondary);
	}
	else
	{
		OnRequestClose.ExecuteIfBound();
		Selected->Execute(bSecondary);
	}
}

FText SSearchEverywhere::GetStatusText() const
{
	return FText::Format(
		LOCTEXT("Status", "{0} results  ·  PgUp/PgDn: move by page  ·  Enter: open/select/run  ·  Shift+Enter: locate asset  ·  Esc: close"),
		FText::AsNumber(FilteredResults.Num()));
}

#undef LOCTEXT_NAMESPACE
