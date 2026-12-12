#include "Pipeline/ShatterCollision.h"

#include "ShatterSmithEditor.h"
#include "Editor.h"
#include "Engine/StaticMesh.h"
#include "GeometryCollection/GeometryCollection.h"
#include "GeometryCollection/GeometryCollectionConvexUtility.h"
#include "GeometryCollection/GeometryCollectionObject.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshEditorSubsystem.h"

void FShatterCollision::SetupPieces(UGeometryCollection* Collection, float MinPieceSize)
{
	if (!Collection) return;

	auto Geometry = Collection->GetGeometryCollection();
	if (!Geometry.IsValid()) return;

	FGeometryCollectionConvexUtility::SetVolumeAttributes(Geometry.Get());
	const TManagedArray<float>* Volumes = Geometry->FindAttribute<float>("Volume", FGeometryCollection::TransformGroup);
	if (!Volumes) return;

	TArray<float> Sizes;
	float biggest = 0.f;
	float average = 0.f;
	float thickness = 0.f;

	for (int32 i = 0; i < Geometry->Children.Num(); i++)
	{
		int32 geo = Geometry->TransformToGeometryIndex[i];
		if (geo == INDEX_NONE || Geometry->Children[i].Num() > 0) continue;

		// side of a cube with the same volume, engine counts it like this too
		float size = FMath::Pow((*Volumes)[i], 1.f / 3.f);
		Sizes.Add(size);
		biggest = FMath::Max(biggest, size);
		average += size;
		thickness += Geometry->BoundingBox[geo].GetSize().GetMin();
	}

	if (Sizes.Num() == 0 || biggest <= 0.f) return;
	average /= Sizes.Num();
	thickness /= Sizes.Num();

	// default is 10 cm for everything, thin pieces were losing half of their hull
	auto Convex = Geometry->GetConvexProperties();
	Convex.SimplificationThreshold = FMath::Clamp(FMath::Min(average * 0.2f, thickness * 0.25f), 0.5f, 10.f);
	Geometry->SetConvexProperties(Convex);

	// sizes in the asset are relative to the biggest piece, not in cm
	// biggest ones always keep hulls, or small props would be only spheres
	float sphereSize = FMath::Min(MinPieceSize / biggest, 0.5f);

	// flat pieces like glass sink into the floor with spheres
	if (thickness < average * 0.5f) sphereSize = 0.f;

	// tiny pieces get one sphere, None would be cheaper but engine has ensures for pieces without geometry
	Collection->SizeSpecificData.Reset();
	if (sphereSize > 0.f)
	{
		AddSizeEntry(Collection, sphereSize, EImplicitTypeEnum::Chaos_Implicit_Sphere);
	}
	AddSizeEntry(Collection, FGeometryCollectionSizeSpecificData().MaxSize, EImplicitTypeEnum::Chaos_Implicit_Convex);

	//todo damage thresholds per size, all pieces use the level ones for now

	int32 spheres = 0;
	for (float size : Sizes)
	{
		if (size / biggest < sphereSize) spheres++;
	}
	UE_LOG(LogShatterEditor, Log, TEXT("%s: %d hulls, %d spheres"), *Collection->GetName(), Sizes.Num() - spheres, spheres);
}

void FShatterCollision::AddSizeEntry(UGeometryCollection* Collection, float MaxSize, EImplicitTypeEnum Shape)
{
	FGeometryCollectionSizeSpecificData Data;
	Data.MaxSize = MaxSize;
	Data.CollisionShapes[0].ImplicitType = Shape;
	Collection->SizeSpecificData.Add(Data);
}

bool FShatterCollision::FixSourceMesh(UStaticMesh* Mesh, int32 HullCount)
{
	if (!Mesh) return false;
	if (!Mesh->GetBodySetup()) Mesh->CreateBodySetup();

	UBodySetup* Body = Mesh->GetBodySetup();
	if (!Body) return false;

	bool bChanged = false;

	// don't touch collision that someone made by hand
	if (Body->AggGeom.GetElementCount() == 0)
	{
		auto MeshEditor = GEditor ? GEditor->GetEditorSubsystem<UStaticMeshEditorSubsystem>() : nullptr;

		//todo verts and precision to settings
		if (!MeshEditor || !MeshEditor->SetConvexDecompositionCollisions(Mesh, HullCount, 16, 100000))
		{
			UE_LOG(LogShatterEditor, Warning, TEXT("Couldn't make simple collision for %s"), *Mesh->GetName());
			return false;
		}
		bChanged = true;
	}

	Body = Mesh->GetBodySetup();
	if (Body->CollisionTraceFlag == CTF_UseComplexAsSimple)
	{
		Body->Modify();
		Body->CollisionTraceFlag = CTF_UseSimpleAndComplex;
		Body->InvalidatePhysicsData();
		Body->CreatePhysicsMeshes();
		Mesh->MarkPackageDirty();
		bChanged = true;
	}

	if (bChanged)
	{
		UE_LOG(LogShatterEditor, Log, TEXT("%s: source collision changed, %d simple shapes"), *Mesh->GetName(), Body->AggGeom.GetElementCount());
	}
	return bChanged;
}
