#pragma once

#include "CoreMinimal.h"
#include "ShatterTypes.h"

class UGeometryCollection;
class UStaticMesh;
struct FManagedArrayCollection;

struct SHATTERSMITHEDITOR_API FShatterFractureParams
{
	EShatterFractureMethod Method = EShatterFractureMethod::Voronoi;
	int32 PieceCount = 16;
	int32 MaxPieces = 64;
	int32 FractureLevels = 1;
	int32 PiecesPerSplit = 4;
	float MinSplitSize = 15.f;
	float MinCollisionSize = 0.f;
	int32 RandomSeed = 0;
	float Grout = 0.f;
	bool bSplitIslands = true;
};

class SHATTERSMITHEDITOR_API FShatterCollectionBuilder
{
public:
	static UGeometryCollection* CreateFromStaticMesh(UStaticMesh* Mesh, const FShatterFractureParams& Params);

	static bool Fracture(UGeometryCollection* Collection, const FShatterFractureParams& Params);

	static int32 CountPieces(const UGeometryCollection* Collection);

	static FString GetOutputFolder(const UObject* SourceAsset);

	static FString GetBaseName(const UObject* SourceAsset);

private:
	static UGeometryCollection* CreateCollectionAsset(const FString& Folder, const FString& AssetName);

	static void AppendMesh(UStaticMesh* Mesh, UGeometryCollection* Collection);

	static bool SplitLargestPieces(FManagedArrayCollection& Collection, const FShatterFractureParams& Params, int32 LevelsLeft, int32 Seed);

	static void FindPieces(const FManagedArrayCollection& Collection, TArray<int32>& OutPieces);
};
