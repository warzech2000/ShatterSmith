#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

class UShatterBreakableComponent;
struct FShatterHit;

SHATTERSMITHEFFECTS_API DECLARE_LOG_CATEGORY_EXTERN(LogShatterEffects, Log, All);

class FShatterSmithEffectsModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	void HandleBreakableReady(UShatterBreakableComponent* Breakable);

	void HandleDamaged(UShatterBreakableComponent* Breakable, const FShatterHit& Hit);

	void HandleBroken(UShatterBreakableComponent* Breakable, const FShatterHit& Hit);

	FDelegateHandle ReadyHandle;
	FDelegateHandle DamagedHandle;
	FDelegateHandle BrokenHandle;
};
