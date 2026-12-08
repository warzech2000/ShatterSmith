#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UGeometryCollection;
class UStaticMesh;

class SHATTERSMITHEDITOR_API FShatterBlueprintBuilder
{
public:
	static UBlueprint* CreateBreakableBlueprint(UStaticMesh* Mesh, UGeometryCollection* Collection);

	static void ApplyDefaults(UBlueprint* Blueprint, UStaticMesh* Mesh, UGeometryCollection* Collection);
};
