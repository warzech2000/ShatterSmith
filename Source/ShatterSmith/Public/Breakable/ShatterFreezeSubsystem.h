#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ShatterFreezeSubsystem.generated.h"

class UGeometryCollection;
class UGeometryCollectionComponent;
class UStaticMesh;

USTRUCT()
struct FShatterPieceMeshes
{
	GENERATED_BODY()

	// one per geometry, null when there is nothing to draw
	UPROPERTY()
	TArray<TObjectPtr<UStaticMesh>> Meshes;
};

struct FShatterFrozenDebris
{
	TWeakObjectPtr<USceneComponent> Pool;
	int32 MeshGroup = INDEX_NONE;
	int32 Pieces = 0;
};

// moves settled debris into the engine ISM pool so the geometry collection can go away
UCLASS()
class SHATTERSMITH_API UShatterFreezeSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;

	static bool CanFreeze(const UGeometryCollection* Collection);

	// returns a handle for Release, INDEX_NONE when nothing got frozen
	int32 Freeze(UGeometryCollectionComponent* Collection);

	void Release(int32 Handle);

	UFUNCTION(BlueprintPure, Category = "ShatterSmith")
	int32 GetFrozenPieces() const { return FrozenPieces; }

	UFUNCTION(BlueprintPure, Category = "ShatterSmith")
	int32 GetPieceMeshCount() const;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	const FShatterPieceMeshes& GetPieceMeshes(UGeometryCollection* Collection);

	UStaticMesh* BuildPieceMesh(const UGeometryCollection* Collection, int32 GeometryIndex);

	// built once per asset, every frozen copy of it shares them so they end up in the same ISM
	UPROPERTY()
	TMap<TObjectPtr<UGeometryCollection>, FShatterPieceMeshes> PieceMeshes;

	TMap<int32, FShatterFrozenDebris> Frozen;

	int32 NextHandle = 0;

	int32 FrozenPieces = 0;
};
