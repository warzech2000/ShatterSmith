#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

class UShatterBreakableComponent;

SHATTERSMITHEFFECTS_API DECLARE_LOG_CATEGORY_EXTERN(LogShatterEffects, Log, All);

class FShatterSmithEffectsModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	void HandleBreakableReady(UShatterBreakableComponent* Breakable);

	FDelegateHandle ReadyHandle;
};
