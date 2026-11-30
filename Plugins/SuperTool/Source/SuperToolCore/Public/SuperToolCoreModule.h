#pragma once

#include "Modules/ModuleManager.h"

class FSuperToolCoreModule final : public IModuleInterface
{
public:
    virtual void StartupModule() override;
    virtual void ShutdownModule() override;
};
