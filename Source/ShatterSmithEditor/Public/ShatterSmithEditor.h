#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

SHATTERSMITHEDITOR_API DECLARE_LOG_CATEGORY_EXTERN(LogShatterEditor, Log, All);

class FShatterSmithEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	void RegisterMenus();
};
