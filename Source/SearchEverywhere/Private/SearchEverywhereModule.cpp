#include "SearchEverywhereModule.h"

#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogSearchEverywhere, Log, All);

void FSearchEverywhereModule::StartupModule()
{
	UE_LOG(LogSearchEverywhere, Display, TEXT("Search Everywhere module started."));
}

void FSearchEverywhereModule::ShutdownModule()
{
	UE_LOG(LogSearchEverywhere, Display, TEXT("Search Everywhere module stopped."));
}

IMPLEMENT_MODULE(FSearchEverywhereModule, SearchEverywhere)
