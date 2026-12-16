#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ShatterPoolSubsystem.generated.h"

class UGeometryCollection;
class UGeometryCollectionComponent;
class USceneComponent;

USTRUCT()
struct FShatterCollectionPool
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<TObjectPtr<UGeometryCollectionComponent>> Idle;

	// idle plus the ones out in the world right now
	int32 Total = 0;

	int32 Size = 0;
};

// keeps a few hidden geometry collections per asset ready, for props that break a lot
UCLASS()
class SHATTERSMITH_API UShatterPoolSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;

	// makes sure the pool for this asset has at least Size collections
	void Warm(UGeometryCollection* Collection, int32 Size);

	// shown, attached and simulating, null when the pool is empty
	UGeometryCollectionComponent* Acquire(UGeometryCollection* Collection, USceneComponent* AttachTo, int32 MaxLevel);

	void Release(UGeometryCollectionComponent* Component);

	UFUNCTION(BlueprintPure, Category = "ShatterSmith")
	int32 GetIdleCount(UGeometryCollection* Collection) const;

	UFUNCTION(BlueprintPure, Category = "ShatterSmith")
	int32 GetReuseCount() const { return Reuses; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	UGeometryCollectionComponent* SpawnIdle(UGeometryCollection* Collection);

	USceneComponent* GetPoolRoot();

	UPROPERTY()
	TMap<TObjectPtr<UGeometryCollection>, FShatterCollectionPool> Pools;

	UPROPERTY()
	TObjectPtr<AActor> PoolActor;

	int32 Reuses = 0;
};
