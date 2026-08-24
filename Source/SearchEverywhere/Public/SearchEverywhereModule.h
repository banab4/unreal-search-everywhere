#pragma once

#include "Modules/ModuleManager.h"

class FSearchEverywhereModule final : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
