#pragma once

#include "CoreMinimal.h"
#include "ShatterTypes.h"
#include "GeometryCollection/Facades/CollectionRemoveOnBreakFacade.h"

class UGeometryCollectionComponent;

class FShatterDebris
{
public:
	// sets up removal timers right after the collection is spawned, returns the mode that was really used
	static EShatterDebrisMode Setup(UGeometryCollectionComponent* Collection, const FShatterGroupSettings& Group, const FShatterQualityPreset& Preset);

	// sleep attributes only show up after the engine inits them, so this is tried until it returns true
	static bool ApplySleepTimes(UGeometryCollectionComponent* Collection, float Lifetime);

	static void ShrinkAll(UGeometryCollectionComponent* Collection, float Duration);

	// true when every simulated piece is asleep
	static bool IsSettled(UGeometryCollectionComponent* Collection);

	static float GetLifetime(const FShatterGroupSettings& Group, const FShatterQualityPreset& Preset);

private:
	static void SetBreakRemoval(UGeometryCollectionComponent* Collection, const TArray<GeometryCollection::Facades::FRemoveOnBreakData>& Data);
};
