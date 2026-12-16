#include "Budget/ShatterBudgetSubsystem.h"

#include "ShatterStats.h"
#include "Breakable/ShatterBreakableComponent.h"
#include "Settings/ShatterPerformanceSettings.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GeometryCollection/GeometryCollectionComponent.h"
#include "GeometryCollection/GeometryCollectionObject.h"
#include "GeometryCollection/GeometryCollection.h"
#include "GeometryCollectionProxyData.h"
#include "ProfilingDebugging/CountersTrace.h"
#include "TimerManager.h"

DECLARE_CYCLE_STAT(TEXT("Check budget"), STAT_ShatterCheckBudget, STATGROUP_ShatterSmith);
DECLARE_DWORD_ACCUMULATOR_STAT(TEXT("Active collections"), STAT_ShatterCollections, STATGROUP_ShatterSmith);
DECLARE_DWORD_ACCUMULATOR_STAT(TEXT("Simulated pieces"), STAT_ShatterPieces, STATGROUP_ShatterSmith);
DECLARE_DWORD_ACCUMULATOR_STAT(TEXT("Swaps"), STAT_ShatterSwaps, STATGROUP_ShatterSmith);
DECLARE_DWORD_ACCUMULATOR_STAT(TEXT("Evictions"), STAT_ShatterEvictions, STATGROUP_ShatterSmith);

// same numbers for insights
TRACE_DECLARE_INT_COUNTER(ShatterCollections, TEXT("ShatterSmith/Active collections"));
TRACE_DECLARE_INT_COUNTER(ShatterPieces, TEXT("ShatterSmith/Simulated pieces"));
TRACE_DECLARE_INT_COUNTER(ShatterSwaps, TEXT("ShatterSmith/Swaps"));
TRACE_DECLARE_INT_COUNTER(ShatterEvictions, TEXT("ShatterSmith/Evictions"));

void UShatterBudgetSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(CheckTimer);
	}
	Entries.Reset();
	TotalPieces = 0;
	Swaps = 0;
	Evictions = 0;
	UpdateStats();

	Super::Deinitialize();
}

bool UShatterBudgetSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UShatterBudgetSubsystem::Register(UShatterBreakableComponent* Breakable, UGeometryCollectionComponent* Collection)
{
	if (!Breakable || !Collection) return;

	Unregister(Breakable);

	FShatterBudgetEntry Entry;
	Entry.Breakable = Breakable;
	Entry.Collection = Collection;
	Entry.Priority = Breakable->GetGroupSettings().BudgetPriority;
	Entry.StartTime = GetWorld()->GetTimeSeconds();

	// level of every transform, so pieces below MaxSimulatedLevel aren't counted
	const UGeometryCollection* Rest = Collection->GetRestCollection();
	if (Rest && Rest->GetGeometryCollection().IsValid())
	{
		const TManagedArray<int32>& Parent = Rest->GetGeometryCollection()->Parent;
		Entry.Levels.SetNum(Parent.Num());
		for (int32 i = 0; i < Parent.Num(); i++)
		{
			int32 level = 0;
			for (int32 p = Parent[i]; p != INDEX_NONE; p = Parent[p]) level++;
			Entry.Levels[i] = level;
		}
	}

	Entries.Add(Entry);
	Swaps++;

	if (!CheckTimer.IsValid())
	{
		GetWorld()->GetTimerManager().SetTimer(CheckTimer, this, &UShatterBudgetSubsystem::CheckBudget, 0.25f, true);
	}

	CheckBudget();
}

void UShatterBudgetSubsystem::Unregister(UShatterBreakableComponent* Breakable)
{
	for (int32 i = Entries.Num() - 1; i >= 0; i--)
	{
		if (Entries[i].Breakable == Breakable)
		{
			TotalPieces -= Entries[i].Pieces;
			Entries.RemoveAt(i);
		}
	}
}

void UShatterBudgetSubsystem::CheckBudget()
{
	SCOPE_CYCLE_COUNTER(STAT_ShatterCheckBudget);

	TotalPieces = 0;
	for (int32 i = Entries.Num() - 1; i >= 0; i--)
	{
		if (!Entries[i].Breakable.IsValid() || !Entries[i].Collection.IsValid())
		{
			Entries.RemoveAt(i);
			continue;
		}

		Entries[i].Pieces = CountPieces(Entries[i]);
		TotalPieces += Entries[i].Pieces;
	}

	const FShatterQualityPreset& Preset = UShatterPerformanceSettings::Get()->GetActivePreset();

	// always keep at least one, even if it's alone over the piece cap
	while (Entries.Num() > 1 && (Entries.Num() > Preset.MaxActiveCollections || TotalPieces > Preset.MaxSimulatedPieces))
	{
		int32 victim = FindVictim();
		if (victim == INDEX_NONE) break;

		UShatterBreakableComponent* Breakable = Entries[victim].Breakable.Get();
		TotalPieces -= Entries[victim].Pieces;
		Entries.RemoveAt(victim);
		Evictions++;

		if (Breakable)
		{
			Breakable->RemoveDebris();
		}
	}

	if (Entries.Num() == 0 && GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(CheckTimer);
	}

	UpdateStats();
}

//todo with more than one pie world the last one to update wins
void UShatterBudgetSubsystem::UpdateStats() const
{
	SET_DWORD_STAT(STAT_ShatterCollections, Entries.Num());
	SET_DWORD_STAT(STAT_ShatterPieces, TotalPieces);
	SET_DWORD_STAT(STAT_ShatterSwaps, Swaps);
	SET_DWORD_STAT(STAT_ShatterEvictions, Evictions);

	TRACE_COUNTER_SET(ShatterCollections, Entries.Num());
	TRACE_COUNTER_SET(ShatterPieces, TotalPieces);
	TRACE_COUNTER_SET(ShatterSwaps, Swaps);
	TRACE_COUNTER_SET(ShatterEvictions, Evictions);
}

int32 UShatterBudgetSubsystem::CountPieces(const FShatterBudgetEntry& Entry) const
{
	const UGeometryCollectionComponent* Collection = Entry.Collection.Get();
	if (!Collection) return 0;

	const FGeometryDynamicCollection* Dynamic = Collection->GetDynamicCollection();
	if (!Dynamic || Dynamic->Active.Num() != Entry.Levels.Num()) return 1;

	// active = its own rigid body right now, children of a whole cluster are not active
	int32 count = 0;
	for (int32 i = 0; i < Entry.Levels.Num(); i++)
	{
		if (Entry.Levels[i] <= Collection->MaxSimulatedLevel && Dynamic->Active[i]) count++;
	}
	return count;
}

int32 UShatterBudgetSubsystem::FindVictim() const
{
	FVector view;
	bool bHasView = GetViewLocation(view);
	double now = GetWorld()->GetTimeSeconds();

	int32 best = INDEX_NONE;
	double bestDist = 0.0;

	// first try without the ones that just broke, so they don't vanish right in front of the player
	for (int32 pass = 0; pass < 2 && best == INDEX_NONE; pass++)
	{
		for (int32 i = 0; i < Entries.Num(); i++)
		{
			const FShatterBudgetEntry& Entry = Entries[i];
			if (pass == 0 && now - Entry.StartTime < 0.5) continue;

			double dist = 0.0;
			if (bHasView && Entry.Collection.IsValid())
			{
				dist = FVector::DistSquared(view, Entry.Collection->Bounds.Origin);
			}

			if (best == INDEX_NONE)
			{
				best = i;
				bestDist = dist;
				continue;
			}

			const FShatterBudgetEntry& Best = Entries[best];
			bool bWorse = false;
			if (Entry.Priority != Best.Priority) bWorse = Entry.Priority < Best.Priority;
			else if (bHasView) bWorse = dist > bestDist;
			else bWorse = Entry.StartTime < Best.StartTime;

			if (bWorse)
			{
				best = i;
				bestDist = dist;
			}
		}
	}

	return best;
}

bool UShatterBudgetSubsystem::GetViewLocation(FVector& OutLocation) const
{
	//todo split screen, only the first player counts now
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC) return false;

	FRotator rotation;
	PC->GetPlayerViewPoint(OutLocation, rotation);
	return true;
}
