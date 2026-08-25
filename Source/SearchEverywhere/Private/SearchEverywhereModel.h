#pragma once

#include "CoreMinimal.h"
#include "SearchEverywhereTypes.h"

struct FSearchEverywhereResultCounts
{
	int32 Assets = 0;
	int32 Actors = 0;
	int32 Actions = 0;
	int32 Settings = 0;
	int32 Consoles = 0;

	int32 Total() const
	{
		return Assets + Actors + Actions + Settings + Consoles;
	}
};

class FSearchEverywhereModel
{
public:
	FSearchEverywhereModel();

	void Refresh();
	void Search(
		const FString& Query,
		TArray<FSearchEverywhereResultPtr>& OutResults,
		int32 MaxResults = 100,
		TOptional<ESearchEverywhereResultKind> KindFilter = TOptional<ESearchEverywhereResultKind>()) const;
	FSearchEverywhereResultCounts GetCounts() const;
	const TArray<FSearchEverywhereResultPtr>& GetAllResults() const { return AllResults; }

private:
	void InvalidateSearchCache() const;

	TArray<TUniquePtr<ISearchEverywhereProvider>> Providers;
	TArray<FSearchEverywhereResultPtr> AllResults;

	// Full match set of the previous search, narrowed further when the query only grows.
	mutable TArray<int32> CachedMatchIndices;
	mutable TArray<int32> ScratchMatchIndices;
	mutable FString CachedNormalizedQuery;
	mutable TOptional<ESearchEverywhereResultKind> CachedKindFilter;
	mutable bool bCachedMatchesValid = false;
};
