#pragma once

#include "CoreMinimal.h"

class UStaticMesh;
struct FToolMenuContext;

class FShatterAssetActions
{
public:
	static void Register();

	static void MakeBreakable(const TArray<UStaticMesh*>& Meshes);

private:
	static void ExecuteMakeBreakable(const FToolMenuContext& MenuContext);
};
