#pragma once

#include "CoreMinimal.h"

class UGeometryCollection;
class UStaticMesh;

struct SHATTERSMITHEDITOR_API FShatterFractureParams
{
	int32 PieceCount = 16;
	int32 RandomSeed = 0;
	float Grout = 0.f;
	bool bSplitIslands = true;
};

class SHATTERSMITHEDITOR_API FShatterCollectionBuilder
{
public:
	static UGeometryCollection* CreateFromStaticMesh(UStaticMesh* Mesh, const FShatterFractureParams& Params);

	static bool FractureVoronoi(UGeometryCollection* Collection, const FShatterFractureParams& Params);

	static FString GetOutputFolder(const UObject* SourceAsset);

	static FString GetBaseName(const UObject* SourceAsset);

private:
	static UGeometryCollection* CreateCollectionAsset(const FString& Folder, const FString& AssetName);

	static void AppendMesh(UStaticMesh* Mesh, UGeometryCollection* Collection);

	static void MakeSites(const FBox& Bounds, int32 Count, int32 Seed, TArray<FVector>& OutSites);
};
