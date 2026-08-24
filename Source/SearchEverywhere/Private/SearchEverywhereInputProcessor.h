#pragma once

#include "Framework/Application/IInputProcessor.h"

class FSearchEverywhereInputProcessor final : public IInputProcessor
{
public:
	explicit FSearchEverywhereInputProcessor(FSimpleDelegate InOpenSearchDelegate);

	virtual void Tick(float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}
	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override;
	virtual const TCHAR* GetDebugName() const override { return TEXT("SearchEverywhereInputProcessor"); }

private:
	FSimpleDelegate OpenSearchDelegate;
};
