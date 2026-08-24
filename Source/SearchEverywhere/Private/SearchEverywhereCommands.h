#pragma once

#include "Framework/Commands/Commands.h"
#include "Styling/AppStyle.h"

class FSearchEverywhereCommands final : public TCommands<FSearchEverywhereCommands>
{
public:
	FSearchEverywhereCommands()
		: TCommands<FSearchEverywhereCommands>(
			TEXT("SearchEverywhere"),
			NSLOCTEXT("Contexts", "SearchEverywhere", "Search Everywhere"),
			NAME_None,
			FAppStyle::GetAppStyleSetName())
	{
	}

	virtual void RegisterCommands() override;

	TSharedPtr<FUICommandInfo> OpenSearch;
};
