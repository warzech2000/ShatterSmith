#pragma once

#include "CoreMinimal.h"
#include "GeometryCollection/GeometryCollectionSimulationTypes.h"

class UGeometryCollection;
class UStaticMesh;

class FShatterCollision
{
public:
	static void SetupPieces(UGeometryCollection* Collection, float MinPieceSize);

	static bool FixSourceMesh(UStaticMesh* Mesh, int32 HullCount);

private:
	static void AddSizeEntry(UGeometryCollection* Collection, float MaxSize, EImplicitTypeEnum Shape);
};
