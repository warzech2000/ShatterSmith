#include "Breakable/ShatterFreezeSubsystem.h"

#include "ShatterSmith.h"
#include "ShatterSmithCompat.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GeometryCollection/GeometryCollection.h"
#include "GeometryCollection/GeometryCollectionComponent.h"
#include "GeometryCollection/GeometryCollectionEngineRemoval.h"
#include "GeometryCollection/GeometryCollectionObject.h"
#include "GeometryCollectionProxyData.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"

#if SHATTER_ISM_POOL
#include "ISMPool/ISMPoolActor.h"
#include "ISMPool/ISMPoolComponent.h"
#include "ISMPool/ISMPoolSubSystem.h"
#endif

void UShatterFreezeSubsystem::Deinitialize()
{
	Frozen.Reset();
	PieceMeshes.Reset();
	FrozenPieces = 0;

	Super::Deinitialize();
}

bool UShatterFreezeSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UShatterFreezeSubsystem::CanFreeze(const UGeometryCollection* Collection)
{
#if SHATTER_ISM_POOL
	// strip on cook with nanite drops the vertices, then there is nothing to build from
	return Collection && Collection->GetGeometryCollection().IsValid() && Collection->GetGeometryCollection()->Vertex.Num() > 0;
#else
	return false;
#endif
}

int32 UShatterFreezeSubsystem::Freeze(UGeometryCollectionComponent* Collection)
{
#if SHATTER_ISM_POOL
	if (!Collection || !CanFreeze(Collection->GetRestCollection())) return INDEX_NONE;

	FGeometryDynamicCollection* Dynamic = Collection->GetDynamicCollection();
	if (!Dynamic) return INDEX_NONE;

	UISMPoolSubSystem* PoolSystem = GetWorld()->GetSubsystem<UISMPoolSubSystem>();
	ULevel* Level = Collection->GetComponentLevel();
	AISMPoolActor* PoolActor = PoolSystem && Level ? PoolSystem->FindISMPoolActor(Level) : nullptr;
	UISMPoolComponent* Pool = PoolActor ? PoolActor->GetISMPoolComp() : nullptr;
	if (!Pool) return INDEX_NONE;

	UGeometryCollection* Rest = const_cast<UGeometryCollection*>(Collection->GetRestCollection());
	const FGeometryCollection& Geometry = *Rest->GetGeometryCollection();
	const FShatterPieceMeshes& Meshes = GetPieceMeshes(Rest);

	const TArray<FTransform3f>& Transforms = Collection->GetComponentSpaceTransforms3f();
	const FTransform& ComponentTransform = Collection->GetComponentTransform();
	FGeometryCollectionDecayDynamicFacade Decay(*Dynamic);

	FShatterFrozenDebris Debris;
	Debris.Pool = Pool;
	Debris.MeshGroup = Pool->CreateMeshGroup();

	for (int32 g = 0; g < Meshes.Meshes.Num(); g++)
	{
		UStaticMesh* Mesh = Meshes.Meshes[g];
		int32 transform = Geometry.TransformIndex[g];
		if (!Mesh || !Transforms.IsValidIndex(transform)) continue;

		// shrinking or already gone, it was leaving anyway
		bool bDecaying = false;
		if (Decay.IsValid())
		{
			for (int32 i = transform; i != INDEX_NONE && !bDecaying; i = Geometry.Parent[i])
			{
				bDecaying = i < Decay.GetDecayAttributeSize() && Decay.GetDecay(i) > 0.f;
			}
		}
		if (bDecaying) continue;

		FISMPoolStaticMeshInstance Instance;
		Instance.StaticMesh = Mesh;

		FTransform WorldTransform = FTransform(Transforms[transform]) * ComponentTransform;
		int32 meshId = Pool->AddMeshToGroup(Debris.MeshGroup, Instance, 1, {});
		Pool->BatchUpdateInstancesTransforms(Debris.MeshGroup, meshId, 0, MakeArrayView(&WorldTransform, 1), true, true, true);
		Debris.Pieces++;
	}

	if (Debris.Pieces == 0)
	{
		Pool->DestroyMeshGroup(Debris.MeshGroup);
		return INDEX_NONE;
	}

	//todo no cap on frozen pieces yet, they stay until the breakable goes
	int32 handle = NextHandle++;
	Frozen.Add(handle, Debris);
	FrozenPieces += Debris.Pieces;
	return handle;
#else
	return INDEX_NONE;
#endif
}

void UShatterFreezeSubsystem::Release(int32 Handle)
{
	FShatterFrozenDebris Debris;
	if (!Frozen.RemoveAndCopyValue(Handle, Debris)) return;

	FrozenPieces -= Debris.Pieces;

#if SHATTER_ISM_POOL
	if (UISMPoolComponent* Pool = Cast<UISMPoolComponent>(Debris.Pool.Get()))
	{
		Pool->DestroyMeshGroup(Debris.MeshGroup);
	}
#endif
}

int32 UShatterFreezeSubsystem::GetPieceMeshCount() const
{
	int32 count = 0;
	for (const auto& It : PieceMeshes)
	{
		for (const UStaticMesh* Mesh : It.Value.Meshes)
		{
			if (Mesh) count++;
		}
	}
	return count;
}

const FShatterPieceMeshes& UShatterFreezeSubsystem::GetPieceMeshes(UGeometryCollection* Collection)
{
	if (const FShatterPieceMeshes* Found = PieceMeshes.Find(Collection)) return *Found;

	//todo this is a hitch on the first freeze of an asset, could be built on break or on a worker
	FShatterPieceMeshes& Meshes = PieceMeshes.Add(Collection);
	int32 num = Collection->GetGeometryCollection()->NumElements(FGeometryCollection::GeometryGroup);
	for (int32 g = 0; g < num; g++)
	{
		Meshes.Meshes.Add(BuildPieceMesh(Collection, g));
	}
	return Meshes;
}

UStaticMesh* UShatterFreezeSubsystem::BuildPieceMesh(const UGeometryCollection* Collection, int32 GeometryIndex)
{
	const FGeometryCollection& Geometry = *Collection->GetGeometryCollection();

	int32 vertexStart = Geometry.VertexStart[GeometryIndex];
	int32 vertexCount = Geometry.VertexCount[GeometryIndex];
	int32 faceStart = Geometry.FaceStart[GeometryIndex];
	int32 faceCount = Geometry.FaceCount[GeometryIndex];
	if (vertexCount <= 0 || faceCount <= 0) return nullptr;

	FMeshDescription Description;
	FStaticMeshAttributes Attributes(Description);
	Attributes.Register();

	int32 uvLayers = Geometry.NumUVLayers();
	auto Positions = Attributes.GetVertexPositions();
	auto Normals = Attributes.GetVertexInstanceNormals();
	auto Tangents = Attributes.GetVertexInstanceTangents();
	auto Signs = Attributes.GetVertexInstanceBinormalSigns();
	auto Colors = Attributes.GetVertexInstanceColors();
	auto UVs = Attributes.GetVertexInstanceUVs();
	auto SlotNames = Attributes.GetPolygonGroupMaterialSlotNames();
	UVs.SetNumChannels(FMath::Max(uvLayers, 1));

	// group per material, empty ones get skipped by the build
	int32 materials = FMath::Max(Collection->Materials.Num(), 1);
	TArray<FPolygonGroupID> Groups;
	for (int32 i = 0; i < materials; i++)
	{
		FPolygonGroupID Group = Description.CreatePolygonGroup();
		SlotNames[Group] = FName(*FString::Printf(TEXT("Mat%d"), i));
		Groups.Add(Group);
	}

	TArray<FVertexInstanceID> Instances;
	Instances.Reserve(vertexCount);
	for (int32 v = 0; v < vertexCount; v++)
	{
		int32 src = vertexStart + v;

		FVertexID Vertex = Description.CreateVertex();
		Positions[Vertex] = Geometry.Vertex[src];

		FVertexInstanceID Instance = Description.CreateVertexInstance(Vertex);
		Normals[Instance] = Geometry.Normal[src];
		Tangents[Instance] = Geometry.TangentU[src];
		Signs[Instance] = FVector3f::DotProduct(FVector3f::CrossProduct(Geometry.Normal[src], Geometry.TangentU[src]), Geometry.TangentV[src]) < 0.f ? -1.f : 1.f;
		Colors[Instance] = FVector4f(Geometry.Color[src]);
		for (int32 l = 0; l < uvLayers; l++)
		{
			UVs.Set(Instance, l, Geometry.GetUV(src, l));
		}
		Instances.Add(Instance);
	}

	int32 triangles = 0;
	for (int32 f = faceStart; f < faceStart + faceCount; f++)
	{
		if (!Geometry.Visible[f]) continue;

		// face indices point into the whole vertex array
		FIntVector Face = Geometry.Indices[f] - FIntVector(vertexStart);
		if (!Instances.IsValidIndex(Face.X) || !Instances.IsValidIndex(Face.Y) || !Instances.IsValidIndex(Face.Z)) continue;

		int32 material = Groups.IsValidIndex(Geometry.MaterialID[f]) ? Geometry.MaterialID[f] : 0;
		Description.CreateTriangle(Groups[material], { Instances[Face.X], Instances[Face.Y], Instances[Face.Z] });
		triangles++;
	}
	if (triangles == 0) return nullptr;

	// pool names its ISMs after the mesh and only checks the actor for clashes, so every piece needs its own base name
	FName MeshName = MakeUniqueObjectName(this, UStaticMesh::StaticClass(), FName(*FString::Printf(TEXT("%s_Piece%d_Frozen"), *Collection->GetName(), GeometryIndex)));
	UStaticMesh* Mesh = NewObject<UStaticMesh>(this, MeshName, RF_Transient);
	for (int32 i = 0; i < materials; i++)
	{
		UMaterialInterface* Material = Collection->Materials.IsValidIndex(i) ? Collection->Materials[i].Get() : nullptr;
		Mesh->GetStaticMaterials().Add(FStaticMaterial(Material, SlotNames[Groups[i]]));
	}

	UStaticMesh::FBuildMeshDescriptionsParams Params;
	Params.bFastBuild = true;
	Params.bCommitMeshDescription = false;
	Params.bMarkPackageDirty = false;
	if (!Mesh->BuildFromMeshDescriptions({ &Description }, Params))
	{
		UE_LOG(LogShatter, Warning, TEXT("Couldn't build piece %d of %s for freezing"), GeometryIndex, *Collection->GetName());
		return nullptr;
	}
	return Mesh;
}
