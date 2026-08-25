#pragma once

#include "CoreMinimal.h"
#include "SearchEverywhereModel.h"
#include "Types/SlateEnums.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Views/SListView.h"

class SEditableTextBox;
class SSearchEverywhereResultsList;
template <typename OptionType>
class SSegmentedControl;

DECLARE_DELEGATE_TwoParams(FOnSearchEverywhereExecute, FSearchEverywhereResultPtr, bool);

class SSearchEverywhere final : public SCompoundWidget
{
public:
	enum class ETab : uint8
	{
		All,
		Asset,
		Actions,
		Settings,
		Console,
		LevelActor
	};

	SLATE_BEGIN_ARGS(SSearchEverywhere) {}
		SLATE_EVENT(FSimpleDelegate, OnRequestClose)
		SLATE_EVENT(FOnSearchEverywhereExecute, OnRequestExecute)
		SLATE_ARGUMENT(FString, InitialQuery)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual FReply OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent) override;
	void FocusSearchBox() const;
	void FocusResultsList() const;
	void SetQuery(const FString& Query);
	int32 GetVisibleResultCount() const { return FilteredResults.Num(); }
	int32 GetSelectedResultIndex() const;
	ETab GetActiveTab() const { return ActiveTab; }
	ETab GetDisplayedTab() const;
	static FText GetTabLabel(ETab Tab);
	static FName GetResultIconName(ESearchEverywhereResultKind Kind);
	static FSlateColor GetResultIconColor(ESearchEverywhereResultKind Kind);

private:
	void RefreshResults();
	bool ConsumePendingQuery();
	void FlushPendingSearch();
	EActiveTimerReturnType HandleSearchDebounceElapsed(double CurrentTime, float DeltaTime);
	void HandleTabChanged(ETab NewTab);
	void CycleTab(int32 Delta);
	TOptional<ESearchEverywhereResultKind> GetKindFilter() const;
	void HandleQueryChanged(const FText& NewText);
	FReply HandleSearchKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent);
	TSharedRef<ITableRow> GenerateResultRow(FSearchEverywhereResultPtr Result, const TSharedRef<STableViewBase>& OwnerTable) const;
	void HandleResultDoubleClicked(FSearchEverywhereResultPtr Result);
	void MoveSelection(int32 Delta, bool bWrap = true);
	void MoveSelectionByPage(int32 Direction);
	void ExecuteSelected(bool bSecondary);
	FText GetStatusText() const;

	FSimpleDelegate OnRequestClose;
	FOnSearchEverywhereExecute OnRequestExecute;
	TSharedPtr<FSearchEverywhereModel> Model;
	TSharedPtr<SSegmentedControl<ETab>> TabControl;
	TSharedPtr<SEditableTextBox> SearchBox;
	TSharedPtr<SSearchEverywhereResultsList> ResultsList;
	TArray<FSearchEverywhereResultPtr> FilteredResults;
	TSharedPtr<FActiveTimerHandle> SearchDebounceHandle;
	FString CurrentQuery;
	FString PendingQuery;
	bool bHasPendingQuery = false;
	ETab ActiveTab = ETab::All;
};
