#include "SearchEverywhereInputProcessor.h"

#include "Framework/Commands/InputChord.h"
#include "SearchEverywhereCommands.h"

FSearchEverywhereInputProcessor::FSearchEverywhereInputProcessor(FSimpleDelegate InOpenSearchDelegate)
	: OpenSearchDelegate(MoveTemp(InOpenSearchDelegate))
{
}

bool FSearchEverywhereInputProcessor::HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.IsRepeat() || !FSearchEverywhereCommands::IsRegistered())
	{
		return false;
	}

	const FInputChord PressedChord(
		InKeyEvent.GetKey(),
		EModifierKey::FromBools(
			InKeyEvent.IsControlDown(),
			InKeyEvent.IsAltDown(),
			InKeyEvent.IsShiftDown(),
			InKeyEvent.IsCommandDown()));

	const TSharedPtr<FUICommandInfo> OpenSearchCommand = FSearchEverywhereCommands::Get().OpenSearch;
	if (!OpenSearchCommand.IsValid() || !OpenSearchCommand->HasActiveChord(PressedChord))
	{
		return false;
	}

	OpenSearchDelegate.ExecuteIfBound();
	return true;
}
