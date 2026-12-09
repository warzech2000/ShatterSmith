#include "Pipeline/ShatterCutter.h"

#include "Pipeline/ShatterCollectionBuilder.h"
#include "FractureEngineFracturing.h"
#include "GeometryCollection/GeometryCollection.h"
#include "PlanarCut.h"


bool FShatterCutter::Cut(FManagedArrayCollection& Collection, const FBox& Bounds, const FShatterFractureParams& Params)
{
	if (!Bounds.IsValid) return false;
	if (Params.PieceCount < 2) return false;

	if (Params.Method == EShatterFractureMethod::Planar)
	{
		return CutPlanar(Collection, Bounds, Params);
	}
	if (Params.Method == EShatterFractureMethod::Brick)
	{
		return CutBricks(Collection, Bounds, Params);
	}

	FRandomStream Stream(Params.RandomSeed);
	TArray<FVector> Sites;

	if (Params.Method == EShatterFractureMethod::ClusteredVoronoi)
	{
		ClusterSites(Bounds, Params.PieceCount, Stream, Sites);
	}
	else if (Params.Method == EShatterFractureMethod::Radial)
	{
		int32 Long, Mid, Thin;
		FVector Size = Bounds.GetSize();
		GetAxes(Size, Long, Mid, Thin);

		// radial looks bad on anything that is not flat
		if (Size[Thin] < Size[Mid] * 0.25)
		{
			RadialSites(Bounds, Params.PieceCount, Stream, Sites);
		}
		else
		{
			RandomSites(Bounds, Params.PieceCount, Stream, Sites);
		}
	}
	else
	{
		RandomSites(Bounds, Params.PieceCount, Stream, Sites);
	}

	return CutVoronoi(Collection, Sites, Params);
}

bool FShatterCutter::CutVoronoi(FManagedArrayCollection& Collection, const TArray<FVector>& Sites, const FShatterFractureParams& Params)
{
	if (Sites.Num() < 2) return false;

	FDataflowTransformSelection Selection;
	Selection.InitializeFromCollection(Collection, true);

	//todo noise on the cut faces, amplitude is 0 for now
	int32 Result = FFractureEngineFracturing::VoronoiFracture(Collection, Selection, Sites, FTransform::Identity,
		Params.RandomSeed, 1.f, FIslandSplitSettings(Params.bSplitIslands), Params.Grout,
		0.f, 0.1f, 0.5f, 2.f, 4, FlatCutPointSpacing, false, 50.f);

	return Result != INDEX_NONE;
}

bool FShatterCutter::CutPlanar(FManagedArrayCollection& Collection, const FBox& Bounds, const FShatterFractureParams& Params)
{
	FVector Size = Bounds.GetSize();
	FRandomStream Stream(Params.RandomSeed);

	int32 Long, Mid, Thin;
	GetAxes(Size, Long, Mid, Thin);

	// longest side counts less, so pieces go along it like wood grain
	//todo move 0.2 to material class settings
	FVector cellSize = Size;
	cellSize[Long] *= 0.2;

	int32 cells[3] = { 1, 1, 1 };
	while (cells[0] * cells[1] * cells[2] < Params.PieceCount)
	{
		int32 widest = 0;
		for (int32 i = 1; i < 3; i++)
		{
			if (cellSize[i] / cells[i] > cellSize[widest] / cells[widest])
			{
				widest = i;
			}
		}
		cells[widest]++;
	}

	TArray<FTransform> Planes;
	for (int32 axis = 0; axis < 3; axis++)
	{
		double step = Size[axis] / cells[axis];

		for (int32 i = 1; i < cells[axis]; i++)
		{
			FVector pos = Bounds.GetCenter();
			pos[axis] = Bounds.Min[axis] + step * (i + Stream.FRandRange(-0.15f, 0.15f));

			FVector normal = FVector::ZeroVector;
			normal[axis] = 1.0;

			// small tilt, more than this and planes start to cross each other
			for (int32 other = 0; other < 3; other++)
			{
				if (other == axis) continue;
				if (Size[other] < KINDA_SMALL_NUMBER) continue;

				double tilt = FMath::Min(step * 0.3 / Size[other], 0.35);
				normal[other] = tilt * Stream.FRandRange(-1.f, 1.f);
			}

			Planes.Add(FTransform(FRotationMatrix::MakeFromZ(normal.GetSafeNormal()).ToQuat(), pos));
		}
	}

	FDataflowTransformSelection Selection;
	Selection.InitializeFromCollection(Collection, true);

	int32 Result = FFractureEngineFracturing::PlaneCutter(Collection, Selection, Bounds, FTransform::Identity, 0,
		Params.RandomSeed, 1.f, FIslandSplitSettings(Params.bSplitIslands), Params.Grout,
		0.f, 0.1f, 0.5f, 2.f, 4, FlatCutPointSpacing, false, 50.f, Planes);

	return Result != INDEX_NONE;
}

bool FShatterCutter::CutBricks(FManagedArrayCollection& Collection, const FBox& Bounds, const FShatterFractureParams& Params)
{
	FVector Size = Bounds.GetSize();
	if (Size.GetMin() < KINDA_SMALL_NUMBER) return false;

	// wall can face X or Y
	int32 along = 0;
	int32 across = 1;
	if (Size.Y > Size.X)
	{
		along = 1;
		across = 0;
	}

	//todo real brick size in settings, now it just shrinks until there is enough of them
	int32 columns = 1;
	int32 rows = 1;
	int32 layers = 1;
	double brickLength = Size.GetMax();
	while (columns * rows * layers < Params.PieceCount)
	{
		columns = FMath::Max(FMath::RoundToInt(Size[along] / brickLength), 1);
		rows = FMath::Max(FMath::RoundToInt(Size.Z * 2.0 / brickLength), 1);
		layers = FMath::Max(FMath::RoundToInt(Size[across] / brickLength), 1);
		brickLength *= 0.95;
	}

	double columnSize = Size[along] / columns;
	double rowSize = Size.Z / rows;
	double layerSize = Size[across] / layers;

	TArray<FBox> Bricks;
	for (int32 l = 0; l < layers; l++)
	{
		for (int32 r = 0; r < rows; r++)
		{
			// every second row is moved by half of the brick
			int32 count = columns;
			double shift = 0.0;
			if ((r + l) % 2 == 1)
			{
				count = columns + 1;
				shift = columnSize * 0.5;
			}

			for (int32 c = 0; c < count; c++)
			{
				// outside bricks are a bit bigger than the mesh so nothing is left uncut
				FBox brick = Bounds.ExpandBy(1.0);

				if (c > 0) brick.Min[along] = Bounds.Min[along] + c * columnSize - shift;
				if (c < count - 1) brick.Max[along] = Bounds.Min[along] + (c + 1) * columnSize - shift;

				if (r > 0) brick.Min.Z = Bounds.Min.Z + r * rowSize;
				if (r < rows - 1) brick.Max.Z = Bounds.Min.Z + (r + 1) * rowSize;

				if (l > 0) brick.Min[across] = Bounds.Min[across] + l * layerSize;
				if (l < layers - 1) brick.Max[across] = Bounds.Min[across] + (l + 1) * layerSize;

				Bricks.Add(brick);
			}
		}
	}

	TUniquePtr<FGeometryCollection> GC(Collection.NewCopy<FGeometryCollection>());
	if (!GC) return false;

	TArray<int32> Bones;
	for (int32 i = 0; i < GC->TransformToGeometryIndex.Num(); i++)
	{
		if (GC->TransformToGeometryIndex[i] == INDEX_NONE) continue;
		if (GC->Children[i].Num() > 0) continue;

		Bones.Add(i);
	}

	FPlanarCells Cells(Bricks, true);
	int32 Result = CutMultipleWithPlanarCells(Cells, *GC, Bones, Params.Grout, 0.0, Params.RandomSeed, FTransform::Identity,
		true, true, nullptr, FVector::ZeroVector, FIslandSplitSettings(Params.bSplitIslands));

	if (Result == INDEX_NONE) return false;

	Collection = static_cast<const FManagedArrayCollection&>(*GC);

	return true;
}

void FShatterCutter::RandomSites(const FBox& Bounds, int32 Count, FRandomStream& Stream, TArray<FVector>& OutSites)
{
	for (int32 i = 0; i < Count; i++)
	{
		FVector site;
		site.X = Stream.FRandRange(Bounds.Min.X, Bounds.Max.X);
		site.Y = Stream.FRandRange(Bounds.Min.Y, Bounds.Max.Y);
		site.Z = Stream.FRandRange(Bounds.Min.Z, Bounds.Max.Z);
		OutSites.Add(site);
	}
}

void FShatterCutter::ClusterSites(const FBox& Bounds, int32 Count, FRandomStream& Stream, TArray<FVector>& OutSites)
{
	//todo cluster count and spread should be in settings
	int32 clusterCount = FMath::Clamp(FMath::RoundToInt(Count / 5.f), 2, Count);
	FVector spread = Bounds.GetSize() * 0.2;

	TArray<FVector> Centers;
	RandomSites(Bounds.ExpandBy(Bounds.GetSize() * -0.1), clusterCount, Stream, Centers);

	for (int32 i = 0; i < Count; i++)
	{
		FVector center = Centers[i % clusterCount];
		FVector dir = Stream.VRand();
		FVector offset = dir * Stream.FRandRange(0.2f, 1.f) * spread;
		FVector site = center + offset;

		// went outside, go the other way
		for (int32 a = 0; a < 3; a++)
		{
			if (site[a] < Bounds.Min[a] || site[a] > Bounds.Max[a])
			{
				site[a] = center[a] - offset[a];
			}
		}

		OutSites.Add(site);
	}
}

void FShatterCutter::RadialSites(const FBox& Bounds, int32 Count, FRandomStream& Stream, TArray<FVector>& OutSites)
{
	int32 Long, Mid, Thin;
	GetAxes(Bounds.GetSize(), Long, Mid, Thin);

	FVector extent = Bounds.GetExtent();

	//todo let user pick the center, random for now
	FVector center = Bounds.GetCenter();
	center[Long] += extent[Long] * Stream.FRandRange(-0.25f, 0.25f);
	center[Mid] += extent[Mid] * Stream.FRandRange(-0.25f, 0.25f);
	OutSites.Add(center);

	int32 left = Count - 1;
	int32 spokes = FMath::Clamp(FMath::RoundToInt(FMath::Sqrt(Count * 2.5f)), 3, 16);
	int32 rings = FMath::Max(FMath::DivideAndRoundUp(left, spokes), 1);

	for (int32 i = 0; i < left; i++)
	{
		int32 ring = i / spokes;
		int32 inRing = FMath::Min(left - ring * spokes, spokes);

		double radius = FMath::Pow((ring + 1.0) / rings, 1.5) * 0.8;
		double angle = (i % spokes + ring * 0.5 + Stream.FRandRange(-0.2f, 0.2f)) * 2.0 * PI / inRing;

		FVector site = center;
		site[Long] += FMath::Cos(angle) * radius * extent[Long];
		site[Mid] += FMath::Sin(angle) * radius * extent[Mid];

		OutSites.Add(Bounds.GetClosestPointTo(site));
	}
}

void FShatterCutter::GetAxes(const FVector& Size, int32& Long, int32& Mid, int32& Thin)
{
	Long = 0;
	Thin = 0;

	for (int32 i = 1; i < 3; i++)
	{
		if (Size[i] > Size[Long]) Long = i;
		if (Size[i] <= Size[Thin]) Thin = i;
	}

	Mid = 3 - Long - Thin;
}
