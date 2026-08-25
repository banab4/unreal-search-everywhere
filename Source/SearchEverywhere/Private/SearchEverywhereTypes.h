#pragma once

#include "CoreMinimal.h"

// Cheap membership gate for search: one bit per lowercase letter, per digit, and one shared bit for
// everything else. A candidate can only match a query if it holds every bit the query needs.
inline uint64 SearchEverywhereGetCharBit(const TCHAR Character)
{
	if (Character >= TEXT('a') && Character <= TEXT('z'))
	{
		return 1ull << static_cast<uint64>(Character - TEXT('a'));
	}
	if (Character >= TEXT('0') && Character <= TEXT('9'))
	{
		return 1ull << static_cast<uint64>(26 + (Character - TEXT('0')));
	}
	if (Character >= TEXT('A') && Character <= TEXT('Z'))
	{
		return 1ull << static_cast<uint64>(Character - TEXT('A'));
	}
	return FChar::IsWhitespace(Character) ? 0ull : 1ull << 36;
}

inline uint64 SearchEverywhereGetCharMask(const FString& Text)
{
	uint64 Mask = 0;
	for (const TCHAR Character : Text)
	{
		Mask |= SearchEverywhereGetCharBit(Character);
	}
	return Mask;
}

// A word starts at the front of the text, after a separator, at a camel hump, at a digit run,
// or at the trailing capital of an acronym, as with the S of HTTPServer.
inline bool SearchEverywhereIsWordBoundary(const FString& Text, const int32 Index)
{
	if (Index <= 0)
	{
		return true;
	}

	const TCHAR Previous = Text[Index - 1];
	const TCHAR Current = Text[Index];
	if (Previous == TEXT('_') || Previous == TEXT('-') || Previous == TEXT('.')
		|| Previous == TEXT('/') || Previous == TEXT('\\') || Previous == TEXT(' '))
	{
		return true;
	}
	if (FChar::IsUpper(Current) && !FChar::IsUpper(Previous))
	{
		return true;
	}
	if (FChar::IsDigit(Current) && !FChar::IsDigit(Previous))
	{
		return true;
	}
	if (FChar::IsUpper(Current) && FChar::IsUpper(Previous)
		&& Index + 1 < Text.Len() && FChar::IsLower(Text[Index + 1]))
	{
		return true;
	}
	return false;
}

// Which characters begin a word. An initialism match must start on one of these, so this rejects
// most candidates before any per-character scan.
inline uint64 SearchEverywhereGetBoundaryCharMask(const FString& Text)
{
	uint64 Mask = 0;
	for (int32 Index = 0; Index < Text.Len(); ++Index)
	{
		if (SearchEverywhereIsWordBoundary(Text, Index))
		{
			Mask |= SearchEverywhereGetCharBit(Text[Index]);
		}
	}
	return Mask;
}

enum class ESearchEverywhereResultKind : uint8
{
	Asset,
	Action,
	Settings,
	Console,
	Actor
};

struct FSearchEverywhereResult
{
	ESearchEverywhereResultKind Kind = ESearchEverywhereResultKind::Asset;
	FString Title;
	FString Subtitle;
	FString SearchText;
	FString DebugIdentity;
	FString NormalizedTitle;
	FString NormalizedSearchText;
	uint64 SearchCharMask = 0;
	uint64 TitleCharMask = 0;
	uint64 TitleBoundaryCharMask = 0;
	TFunction<bool()> CanExecuteAction;
	TFunction<void()> ExecuteAction;
	TFunction<void()> SecondaryAction;

	// Search scans every gathered result on each keystroke, so lowercase once at gather time.
	void CacheNormalizedSearchKeys()
	{
		NormalizedTitle = Title.ToLower();
		NormalizedSearchText = SearchText.ToLower();
		TitleCharMask = SearchEverywhereGetCharMask(NormalizedTitle);
		TitleBoundaryCharMask = SearchEverywhereGetBoundaryCharMask(Title);
		SearchCharMask = TitleCharMask | SearchEverywhereGetCharMask(NormalizedSearchText);
	}

	bool CanExecute() const
	{
		return !CanExecuteAction || CanExecuteAction();
	}

	void Execute(bool bSecondary = false) const
	{
		if (!CanExecute())
		{
			return;
		}

		if (bSecondary && SecondaryAction)
		{
			SecondaryAction();
		}
		else if (ExecuteAction)
		{
			ExecuteAction();
		}
	}
};

using FSearchEverywhereResultPtr = TSharedPtr<FSearchEverywhereResult>;

class ISearchEverywhereProvider
{
public:
	virtual ~ISearchEverywhereProvider() = default;
	virtual ESearchEverywhereResultKind GetKind() const = 0;
	virtual void GatherResults(TArray<FSearchEverywhereResultPtr>& OutResults) const = 0;
};

inline FString SearchEverywhereKindToString(const ESearchEverywhereResultKind Kind)
{
	switch (Kind)
	{
	case ESearchEverywhereResultKind::Asset:
		return TEXT("Asset");
	case ESearchEverywhereResultKind::Actor:
		return TEXT("Actor");
	case ESearchEverywhereResultKind::Action:
		return TEXT("Action");
	case ESearchEverywhereResultKind::Settings:
		return TEXT("Settings");
	case ESearchEverywhereResultKind::Console:
		return TEXT("Console");
	default:
		return TEXT("Unknown");
	}
}
