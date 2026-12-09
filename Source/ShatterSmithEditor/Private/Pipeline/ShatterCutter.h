#pragma once

#include "CoreMinimal.h"

struct FManagedArrayCollection;
struct FShatterFractureParams;

class FShatterCutter
{
public:
	// big value so engine doesn't add extra triangles on flat cuts
	static constexpr float FlatCutPointSpacing = 10000.f;

	static bool Cut(FManagedArrayCollection& Collection, const FBox& Bounds, const FShatterFractureParams& Params);

private:
	static bool CutVoronoi(FManagedArrayCollection& Collection, const TArray<FVector>& Sites, const FShatterFractureParams& Params);
	static bool CutPlanar(FManagedArrayCollection& Collection, const FBox& Bounds, const FShatterFractureParams& Params);
	static bool CutBricks(FManagedArrayCollection& Collection, const FBox& Bounds, const FShatterFractureParams& Params);

	static void RandomSites(const FBox& Bounds, int32 Count, FRandomStream& Stream, TArray<FVector>& OutSites);
	static void ClusterSites(const FBox& Bounds, int32 Count, FRandomStream& Stream, TArray<FVector>& OutSites);
	static void RadialSites(const FBox& Bounds, int32 Count, FRandomStream& Stream, TArray<FVector>& OutSites);

	static void GetAxes(const FVector& Size, int32& Long, int32& Mid, int32& Thin);
};
