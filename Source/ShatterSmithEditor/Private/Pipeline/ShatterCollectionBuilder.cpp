#include "Pipeline/ShatterCollectionBuilder.h"

#include "ShatterSmithEditor.h"
#include "Settings/ShatterSettings.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "Engine/StaticMesh.h"
#include "FractureEngineFracturing.h"
#include "GeometryCollection/GeometryCollection.h"
#include "GeometryCollection/GeometryCollectionAlgo.h"
#include "GeometryCollection/GeometryCollectionClusteringUtility.h"
#include "GeometryCollection/GeometryCollectionEngineConversion.h"
#include "GeometryCollection/GeometryCollectionObject.h"
#include "GeometryCollection/GeometryCollectionUtility.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"

namespace
{
	constexpr float FlatCutPointSpacing = 10000.f;
}

UGeometryCollection* FShatterCollectionBuilder::CreateFromStaticMesh(UStaticMesh* Mesh, const FShatterFractureParams& Params)
{
	if (!Mesh) return nullptr;

	const UShatterSettings* Settings = UShatterSettings::Get();
	const FString AssetName = Settings->CollectionPrefix + GetBaseName(Mesh);

	UGeometryCollection* Collection = CreateCollectionAsset(GetOutputFolder(Mesh), AssetName);
	if (!Collection) return nullptr;

	AppendMesh(Mesh, Collection);

	if (!FractureVoronoi(Collection, Params))
	{
		UE_LOG(LogShatterEditor, Warning, TEXT("Voronoi fracture failed for %s, collection is left unbroken"), *Mesh->GetName());
	}

	Collection->UpdateGeometryDependentProperties();
	Collection->RebuildRenderData();

	FAssetRegistryModule::AssetCreated(Collection);
	Collection->MarkPackageDirty();

	return Collection;
}

bool FShatterCollectionBuilder::FractureVoronoi(UGeometryCollection* Collection, const FShatterFractureParams& Params)
{
	if (!Collection) return false;

	TSharedPtr<FGeometryCollection, ESPMode::ThreadSafe> Source = Collection->GetGeometryCollection();
	if (!Source.IsValid() || Source->NumElements(FGeometryCollection::GeometryGroup) == 0) return false;

	TArray<FMatrix> GlobalMatrices;
	GeometryCollectionAlgo::GlobalMatrices(Source->Transform, Source->Parent, GlobalMatrices);

	FBox Bounds(ForceInit);
	for (int32 i = 0; i < Source->BoundingBox.Num(); ++i)
	{
		Bounds += Source->BoundingBox[i].TransformBy(GlobalMatrices[Source->TransformIndex[i]]);
	}

	TArray<FVector> Sites;
	MakeSites(Bounds, Params.PieceCount, Params.RandomSeed, Sites);
	if (Sites.Num() < 2) return false;

	FManagedArrayCollection Working(*Source);

	FDataflowTransformSelection Selection;
	Selection.InitializeFromCollection(Working, true);

	const int32 Result = FFractureEngineFracturing::VoronoiFracture(
		Working,
		Selection,
		Sites,
		FTransform::Identity,
		Params.RandomSeed,
		1.f,
		FIslandSplitSettings(Params.bSplitIslands),
		Params.Grout,
		0.f,
		0.1f,
		0.5f,
		2.f,
		4,
		FlatCutPointSpacing,
		false,
		50.f);

	if (Result == INDEX_NONE) return false;

	for (int32 Level = 1; Level < Params.FractureLevels; ++Level)
	{
		if (!SplitLargestPieces(Working, Params, Params.FractureLevels - Level, Params.RandomSeed + Level)) break;
	}

	TSharedPtr<FGeometryCollection, ESPMode::ThreadSafe> Fractured(Working.NewCopy<FGeometryCollection>());
	FGeometryCollectionClusteringUtility::UpdateHierarchyLevelOfChildren(Fractured.Get(), -1);
	::GeometryCollection::GenerateTemporaryGuids(Fractured.Get(), 0, true);

	Collection->SetGeometryCollection(Fractured);
	Collection->InvalidateCollection();
	Collection->RebuildRenderData();

	return true;
}

bool FShatterCollectionBuilder::SplitLargestPieces(FManagedArrayCollection& Collection, const FShatterFractureParams& Params, int32 LevelsLeft, int32 Seed)
{
	if (Params.PiecesPerSplit < 2 || LevelsLeft < 1) return false;

	TArray<int32> Pieces;
	FindPieces(Collection, Pieces);

	const int32 LevelBudget = (Params.MaxPieces - Pieces.Num()) / LevelsLeft;
	const int32 SplitCount = LevelBudget / (Params.PiecesPerSplit - 1);
	if (SplitCount < 1) return false;

	FGeometryCollectionClusteringUtility::UpdateHierarchyLevelOfChildren(Collection, -1);

	const TManagedArray<int32>& Levels = Collection.GetAttribute<int32>(FTransformCollection::LevelAttribute, FGeometryCollection::TransformGroup);
	const TManagedArray<int32>& GeometryIndices = Collection.GetAttribute<int32>(FGeometryCollection::TransformToGeometryIndexAttribute, FGeometryCollection::TransformGroup);
	const TManagedArray<FBox>& BoundingBoxes = Collection.GetAttribute<FBox>(FGeometryCollection::BoundingBoxAttribute, FGeometryCollection::GeometryGroup);

	int32 DeepestLevel = 0;
	for (int32 Piece : Pieces)
	{
		DeepestLevel = FMath::Max(DeepestLevel, Levels[Piece]);
	}

	TArray<TPair<double, int32>> Candidates;
	for (int32 Piece : Pieces)
	{
		if (Levels[Piece] != DeepestLevel) continue;

		const FVector Size = BoundingBoxes[GeometryIndices[Piece]].GetSize();
		if (Size.GetMax() < Params.MinSplitSize) continue;

		Candidates.Emplace(Size.X * Size.Y * Size.Z, Piece);
	}
	if (Candidates.Num() == 0) return false;

	Candidates.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B)
	{
		return A.Key > B.Key;
	});

	FDataflowTransformSelection Selection;
	Selection.InitializeFromCollection(Collection, false);
	for (int32 i = 0; i < FMath::Min(SplitCount, Candidates.Num()); ++i)
	{
		Selection.SetSelected(Candidates[i].Value);
	}

	FUniformFractureSettings SplitSettings;
	SplitSettings.Transform = FTransform::Identity;
	SplitSettings.MinVoronoiSites = Params.PiecesPerSplit;
	SplitSettings.MaxVoronoiSites = Params.PiecesPerSplit;
	SplitSettings.InternalMaterialID = INDEX_NONE;
	SplitSettings.RandomSeed = Seed;
	SplitSettings.ChanceToFracture = 1.f;
	SplitSettings.GroupFracture = false;
	SplitSettings.SplitIslands = Params.bSplitIslands;
	SplitSettings.Grout = Params.Grout;
	SplitSettings.NoiseSettings.Amplitude = 0.f;
	SplitSettings.NoiseSettings.PointSpacing = FlatCutPointSpacing;
	SplitSettings.AddSamplesForCollision = false;
	SplitSettings.CollisionSampleSpacing = 50.f;

	return FFractureEngineFracturing::UniformFracture(Collection, Selection, SplitSettings) != INDEX_NONE;
}

void FShatterCollectionBuilder::FindPieces(const FManagedArrayCollection& Collection, TArray<int32>& OutPieces)
{
	const TManagedArray<TSet<int32>>& Children = Collection.GetAttribute<TSet<int32>>(FTransformCollection::ChildrenAttribute, FGeometryCollection::TransformGroup);
	const TManagedArray<int32>& GeometryIndices = Collection.GetAttribute<int32>(FGeometryCollection::TransformToGeometryIndexAttribute, FGeometryCollection::TransformGroup);

	for (int32 i = 0; i < Children.Num(); ++i)
	{
		if (Children[i].Num() == 0 && GeometryIndices[i] != INDEX_NONE)
		{
			OutPieces.Add(i);
		}
	}
}

int32 FShatterCollectionBuilder::CountPieces(const UGeometryCollection* Collection)
{
	if (!Collection || !Collection->GetGeometryCollection().IsValid()) return 0;

	TArray<int32> Pieces;
	FindPieces(*Collection->GetGeometryCollection(), Pieces);
	return Pieces.Num();
}

FString FShatterCollectionBuilder::GetOutputFolder(const UObject* SourceAsset)
{
	const UShatterSettings* Settings = UShatterSettings::Get();

	FString Folder;
	if (Settings->bPlaceNextToSource && SourceAsset)
	{
		Folder = FPackageName::GetLongPackagePath(SourceAsset->GetOutermost()->GetName());
	}
	else
	{
		Folder = Settings->OutputRoot.Path.IsEmpty() ? FString(TEXT("/Game")) : Settings->OutputRoot.Path;
	}

	if (!Settings->OutputFolderName.IsEmpty())
	{
		Folder = Folder / Settings->OutputFolderName;
	}

	return Folder;
}

FString FShatterCollectionBuilder::GetBaseName(const UObject* SourceAsset)
{
	if (!SourceAsset) return FString();

	FString Name = SourceAsset->GetName();
	const TCHAR* Prefixes[] = { TEXT("SM_"), TEXT("S_"), TEXT("GC_") };
	for (const TCHAR* Prefix : Prefixes)
	{
		if (Name.StartsWith(Prefix) && Name.Len() > FCString::Strlen(Prefix))
		{
			Name.RightChopInline(FCString::Strlen(Prefix));
			break;
		}
	}

	return Name;
}

UGeometryCollection* FShatterCollectionBuilder::CreateCollectionAsset(const FString& Folder, const FString& AssetName)
{
	FAssetToolsModule& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools");

	FString PackageName;
	FString UniqueName;
	AssetTools.Get().CreateUniqueAssetName(Folder / AssetName, TEXT(""), PackageName, UniqueName);

	UPackage* Package = CreatePackage(*PackageName);
	if (!Package) return nullptr;

	return NewObject<UGeometryCollection>(Package, FName(*UniqueName), RF_Public | RF_Standalone | RF_Transactional);
}

void FShatterCollectionBuilder::AppendMesh(UStaticMesh* Mesh, UGeometryCollection* Collection)
{
	TArray<TObjectPtr<UMaterialInterface>> Materials;
	for (const FStaticMaterial& StaticMaterial : Mesh->GetStaticMaterials())
	{
		Materials.Add(StaticMaterial.MaterialInterface);
	}

	Collection->EnableNanite = Mesh->IsNaniteEnabled();
	Collection->GeometrySource.Emplace(FSoftObjectPath(Mesh), FTransform::Identity, Materials, false, false);

	FGeometryCollectionEngineConversion::AppendStaticMesh(Mesh, Materials, FTransform::Identity, Collection, false, false, false, false);
	Collection->InitializeMaterials(false);

	TSharedPtr<FGeometryCollection, ESPMode::ThreadSafe> Geometry = Collection->GetGeometryCollection();
	if (Geometry.IsValid() && FGeometryCollectionClusteringUtility::ContainsMultipleRootBones(Geometry.Get()))
	{
		FGeometryCollectionClusteringUtility::ClusterAllBonesUnderNewRoot(Geometry.Get());
	}

	Collection->InvalidateCollection();
	Collection->RebuildRenderData();
}

void FShatterCollectionBuilder::MakeSites(const FBox& Bounds, int32 Count, int32 Seed, TArray<FVector>& OutSites)
{
	if (!Bounds.IsValid) return;

	FRandomStream Stream(Seed);
	OutSites.Reserve(Count);

	for (int32 i = 0; i < Count; ++i)
	{
		OutSites.Emplace(
			Stream.FRandRange(Bounds.Min.X, Bounds.Max.X),
			Stream.FRandRange(Bounds.Min.Y, Bounds.Max.Y),
			Stream.FRandRange(Bounds.Min.Z, Bounds.Max.Z));
	}
}
