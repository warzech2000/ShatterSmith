#pragma once

#include "CoreMinimal.h"

class UStaticMesh;
struct FToolMenuContext;

class FShatterFolderActions
{
public:
	static void Register();

	static void FindMeshes(const TArray<FString>& Folders, TArray<UStaticMesh*>& OutMeshes, int32& OutSkipped);

private:
	static void ExecuteMakeBreakable(const FToolMenuContext& MenuContext);

	static bool HasBreakable(UStaticMesh* Mesh);
};
