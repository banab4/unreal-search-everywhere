#pragma once

#include "CoreMinimal.h"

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
	TFunction<bool()> CanExecuteAction;
	TFunction<void()> ExecuteAction;
	TFunction<void()> SecondaryAction;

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
