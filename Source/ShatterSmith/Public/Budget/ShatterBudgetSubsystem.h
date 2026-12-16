#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ShatterBudgetSubsystem.generated.h"

class UGeometryCollectionComponent;
class UShatterBreakableComponent;

struct FShatterBudgetEntry
{
	TWeakObjectPtr<UShatterBreakableComponent> Breakable;
	TWeakObjectPtr<UGeometryCollectionComponent> Collection;
	TArray<int32> Levels;
	int32 Priority = 0;
	double StartTime = 0.0;
	int32 Pieces = 0;
};

UCLASS()
class SHATTERSMITH_API UShatterBudgetSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;

	void Register(UShatterBreakableComponent* Breakable, UGeometryCollectionComponent* Collection);

	void Unregister(UShatterBreakableComponent* Breakable);

	// runs on a timer while something is broken, can be called to check right away
	UFUNCTION(BlueprintCallable, Category = "ShatterSmith")
	void CheckBudget();

	UFUNCTION(BlueprintPure, Category = "ShatterSmith")
	int32 GetActiveCollections() const { return Entries.Num(); }

	UFUNCTION(BlueprintPure, Category = "ShatterSmith")
	int32 GetSimulatedPieces() const { return TotalPieces; }

	UFUNCTION(BlueprintPure, Category = "ShatterSmith")
	int32 GetEvictions() const { return Evictions; }

	UFUNCTION(BlueprintPure, Category = "ShatterSmith")
	int32 GetSwaps() const { return Swaps; }

	bool GetViewLocation(FVector& OutLocation) const;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	int32 CountPieces(const FShatterBudgetEntry& Entry) const;

	int32 FindVictim() const;

	void UpdateStats() const;

	TArray<FShatterBudgetEntry> Entries;

	FTimerHandle CheckTimer;

	int32 TotalPieces = 0;

	int32 Evictions = 0;

	int32 Swaps = 0;
};
