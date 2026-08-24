#pragma once

#include "Modules/ModuleManager.h"

class IConsoleObject;
class IInputProcessor;
struct FSearchEverywhereResult;
class SSearchEverywhere;
class SWidget;
class SWindow;

class FSearchEverywhereModule final : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

	void OpenSearchWindow(const FString& InitialQuery = FString());
	void CloseSearchWindow();
	bool IsSearchWindowOpen() const;

private:
	void ExecuteSearchResult(TSharedPtr<FSearchEverywhereResult> Result, bool bSecondary);
	void HandleSearchWindowClosed(const TSharedRef<SWindow>& ClosedWindow);
	void RegisterConsoleCommands();
	void UnregisterConsoleCommands();

	TSharedPtr<SWindow> SearchWindow;
	TSharedPtr<SSearchEverywhere> SearchWidget;
	TWeakPtr<SWindow> ParentWindow;
	TWeakPtr<SWidget> PreviousKeyboardFocus;
	TSharedPtr<FSearchEverywhereResult> PendingExecution;
	bool bPendingSecondaryExecution = false;
	bool bRestoreFocusOnClose = true;
	TSharedPtr<IInputProcessor> InputProcessor;
	IConsoleObject* OpenConsoleCommand = nullptr;
	IConsoleObject* CloseConsoleCommand = nullptr;
	IConsoleObject* DumpConsoleCommand = nullptr;
};
