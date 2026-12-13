#include "Breakable/ShatterDebris.h"

#include "ShatterSmith.h"
#include "GeometryCollection/GeometryCollection.h"
#include "GeometryCollection/GeometryCollectionComponent.h"
#include "GeometryCollection/GeometryCollectionEngineRemoval.h"
#include "GeometryCollection/GeometryCollectionObject.h"
#include "GeometryCollectionProxyData.h"

using GeometryCollection::Facades::FRemoveOnBreakData;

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

	//todo freeze into instances, fades for now
	if (mode == EShatterDebrisMode::FreezeToInstances) mode = EShatterDebrisMode::Fade;

	Collection->bAllowRemovalOnSleep = mode == EShatterDebrisMode::RemoveOnSleep;

	const FGeometryCollection& Geometry = *Rest->GetGeometryCollection();
	const TManagedArray<float>* Volumes = Geometry.FindAttribute<float>("Volume", FGeometryCollection::TransformGroup);

	float lifetime = GetLifetime(Group, Preset);
	float tinySize = Group.bOverrideMinCollisionSize ? Group.MinCollisionPieceSize : Preset.MinCollisionPieceSize;
	float scale = Collection->GetComponentScale().GetAbsMax();

	TArray<FRemoveOnBreakData> Data;
	Data.SetNum(Geometry.Parent.Num());
	bool bAny = false;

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
		}
		else if (mode == EShatterDebrisMode::Fade)
		{
			Data[i] = FRemoveOnBreakData(true, FVector2f(lifetime * 0.8f, lifetime * 1.2f), false, FVector2f(1.f, 2.f));
			bAny = true;
		}
	}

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
