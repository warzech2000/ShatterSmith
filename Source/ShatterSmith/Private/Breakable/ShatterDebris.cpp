#include "Breakable/ShatterDebris.h"

#include "ShatterSmith.h"
#include "Breakable/ShatterFreezeSubsystem.h"
#include "GeometryCollection/GeometryCollection.h"
#include "GeometryCollection/GeometryCollectionComponent.h"
#include "GeometryCollection/GeometryCollectionEngineRemoval.h"
#include "GeometryCollection/GeometryCollectionObject.h"
#include "GeometryCollectionProxyData.h"

using GeometryCollection::Facades::FRemoveOnBreakData;

// comes from Config/Engine.ini of the plugin, hits the world and nothing else
static const FName SmallDebrisProfile("ShatterSmallDebris");

EShatterDebrisMode FShatterDebris::Setup(UGeometryCollectionComponent* Collection, const FShatterGroupSettings& Group, const FShatterQualityPreset& Preset)
{
	EShatterDebrisMode mode = Group.DebrisMode;
	if (!Collection) return mode;

	const UGeometryCollection* Rest = Collection->GetRestCollection();
	if (!Rest || !Rest->GetGeometryCollection().IsValid()) return mode;

	if (mode == EShatterDebrisMode::RemoveOnSleep && !Rest->bRemoveOnMaxSleep)
	{
		UE_LOG(LogShatter, Warning, TEXT("%s has no remove on sleep, run Make Breakable again. Fading instead"), *Rest->GetName());
		mode = EShatterDebrisMode::Fade;
	}

	if (mode == EShatterDebrisMode::FreezeToInstances && !UShatterFreezeSubsystem::CanFreeze(Rest))
	{
		UE_LOG(LogShatter, Warning, TEXT("%s can't be frozen into instances (needs 5.6 and mesh data). Fading instead"), *Rest->GetName());
		mode = EShatterDebrisMode::Fade;
	}

	Collection->bAllowRemovalOnSleep = mode == EShatterDebrisMode::RemoveOnSleep;

	const FGeometryCollection& Geometry = *Rest->GetGeometryCollection();
	const TManagedArray<float>* Volumes = Geometry.FindAttribute<float>("Volume", FGeometryCollection::TransformGroup);

	float lifetime = GetLifetime(Group, Preset);
	float tinySize = Group.bOverrideMinCollisionSize ? Group.MinCollisionPieceSize : Preset.MinCollisionPieceSize;
	float scale = Collection->GetComponentScale().GetAbsMax();

	TArray<FRemoveOnBreakData> Data;
	Data.SetNum(Geometry.Parent.Num());
	bool bAny = false;
	TArray<int32> Small;
	TArray<int32> Normal;

	for (int32 i = 0; i < Data.Num(); i++)
	{
		// root stays, if it never broke there is nothing to clean
		if (Geometry.Parent[i] == INDEX_NONE) continue;

		float size = Volumes ? FMath::Pow((*Volumes)[i], 1.f / 3.f) * scale : 0.f;

		// tiny ones only have a sphere and are hard to see anyway, they go in every mode
		if (Volumes && size < tinySize)
		{
			Data[i] = FRemoveOnBreakData(true, FVector2f(1.f, 3.f), false, FVector2f(0.5f, 1.f));
			bAny = true;
			Small.Add(i);
			continue;
		}

		Normal.Add(i);
		if (mode == EShatterDebrisMode::Fade)
		{
			Data[i] = FRemoveOnBreakData(true, FVector2f(lifetime * 0.8f, lifetime * 1.2f), false, FVector2f(1.f, 2.f));
			bAny = true;
		}
	}

	// hulls are the same on every quality, lower ones just let more pieces skip each other
	// pooled ones can still have this from last time, so the normal ones get cleared
	Collection->SetPerParticleCollisionProfileName(Normal, NAME_None);
	Collection->SetPerParticleCollisionProfileName(Small, SmallDebrisProfile);

	if (bAny)
	{
		SetBreakRemoval(Collection, Data);
	}

	return mode;
}

bool FShatterDebris::ApplySleepTimes(UGeometryCollectionComponent* Collection, float Lifetime)
{
	if (!Collection || !Collection->GetRestCollection()) return true;

	FGeometryDynamicCollection* Dynamic = Collection->GetDynamicCollection();
	if (!Dynamic) return false;

	FGeometryCollectionRemoveOnSleepDynamicFacade Sleep(*Dynamic);
	if (!Sleep.IsValid()) return false;

	const TManagedArray<int32>& Parent = Collection->GetRestCollection()->GetGeometryCollection()->Parent;
	FRandomStream random(Parent.Num());

	for (int32 i = 0; i < Parent.Num(); i++)
	{
		if (Parent[i] == INDEX_NONE) continue;

		Sleep.SetMaxSleepTime(i, random.FRandRange(Lifetime * 0.8f, Lifetime * 1.2f));
		Sleep.SetSleepRemovalDuration(i, random.FRandRange(1.f, 2.f));
	}
	return true;
}

void FShatterDebris::ShrinkAll(UGeometryCollectionComponent* Collection, float Duration)
{
	if (!Collection || !Collection->GetRestCollection()) return;

	const TManagedArray<int32>& Parent = Collection->GetRestCollection()->GetGeometryCollection()->Parent;

	TArray<FRemoveOnBreakData> Data;
	Data.SetNum(Parent.Num());
	for (int32 i = 0; i < Data.Num(); i++)
	{
		if (Parent[i] == INDEX_NONE) continue;
		Data[i] = FRemoveOnBreakData(true, FVector2f(0.f, 0.f), false, FVector2f(Duration, Duration));
	}

	SetBreakRemoval(Collection, Data);
}

bool FShatterDebris::IsSettled(UGeometryCollectionComponent* Collection)
{
	if (!Collection || !Collection->GetRestCollection()) return true;

	FGeometryDynamicCollection* Dynamic = Collection->GetDynamicCollection();
	if (!Dynamic) return false;

	FGeometryCollectionDynamicStateFacade State(*Dynamic);
	if (!State.IsValid()) return false;

	const FGeometryCollection& Geometry = *Collection->GetRestCollection()->GetGeometryCollection();
	const TManagedArray<int32>* Levels = Geometry.FindAttribute<int32>("Level", FGeometryCollection::TransformGroup);

	for (int32 i = 0; i < Geometry.Parent.Num(); i++)
	{
		// deeper than the sim level never gets made, those still say active
		if (Levels && (*Levels)[i] > Collection->MaxSimulatedLevel) continue;

		if (State.IsActive(i) && !State.IsSleeping(i)) return false;
	}
	return true;
}

float FShatterDebris::GetLifetime(const FShatterGroupSettings& Group, const FShatterQualityPreset& Preset)
{
	return Group.DebrisLifetime * Preset.DebrisLifetimeScale;
}

void FShatterDebris::SetBreakRemoval(UGeometryCollectionComponent* Collection, const TArray<FRemoveOnBreakData>& Data)
{
	FGeometryDynamicCollection* Dynamic = Collection->GetDynamicCollection();
	if (!Dynamic) return;

	// dynamic facade can only copy from a rest facade, so build a small one with just our values
	FManagedArrayCollection Temp;
	Temp.AddElements(Data.Num(), FGeometryCollection::TransformGroup);

	GeometryCollection::Facades::FCollectionRemoveOnBreakFacade TempFacade(Temp);
	TempFacade.DefineSchema();
	for (int32 i = 0; i < Data.Num(); i++)
	{
		if (Data[i].IsEnabled())
		{
			TempFacade.SetFromIndexArray({ i }, Data[i]);
		}
	}

	FGeometryCollectionDecayDynamicFacade Decay(*Dynamic);
	Decay.AddAttributes();

	FGeometryCollectionRemoveOnBreakDynamicFacade Removal(*Dynamic);
	Removal.DefineSchema();
	Removal.SetAttributeValues(TempFacade);
}
