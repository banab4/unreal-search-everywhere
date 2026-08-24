#include "SearchEverywhereCommands.h"

#define LOCTEXT_NAMESPACE "SearchEverywhereCommands"

void FSearchEverywhereCommands::RegisterCommands()
{
	UI_COMMAND(
		OpenSearch,
		"Search Everywhere",
		"Search project assets, actors in the current editor world, and executable level editor commands.",
		EUserInterfaceActionType::Button,
		FInputChord(EKeys::T, EModifierKey::Control));
}

#undef LOCTEXT_NAMESPACE
