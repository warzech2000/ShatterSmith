#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UGeometryCollection;
class UStaticMesh;
struct FShatterFracturePlan;

class SHATTERSMITHEDITOR_API FShatterBlueprintBuilder
{
public:
	static UBlueprint* CreateBreakableBlueprint(UStaticMesh* Mesh, UGeometryCollection* Collection, const FShatterFracturePlan& Plan);

	static void ApplyDefaults(UBlueprint* Blueprint, UStaticMesh* Mesh, UGeometryCollection* Collection, const FShatterFracturePlan& Plan);
};
