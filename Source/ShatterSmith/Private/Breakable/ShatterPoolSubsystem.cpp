#include "Breakable/ShatterPoolSubsystem.h"

#include "ShatterSmith.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GeometryCollection/GeometryCollectionComponent.h"
#include "GeometryCollection/GeometryCollectionObject.h"

void UShatterPoolSubsystem::Deinitialize()
{
	Pools.Reset();
	PoolActor = nullptr;

	Super::Deinitialize();
}

bool UShatterPoolSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UShatterPoolSubsystem::Warm(UGeometryCollection* Collection, int32 Size)
{
	if (!Collection || Size <= 0) return;

	FShatterCollectionPool& Pool = Pools.FindOrAdd(Collection);
	Pool.Size = FMath::Max(Pool.Size, Size);

	//todo spread this over a few frames, every prop of a new asset warms on the same frame now
	while (Pool.Total < Pool.Size)
	{
		UGeometryCollectionComponent* Component = SpawnIdle(Collection);
		if (!Component) break;

		Pool.Idle.Add(Component);
		Pool.Total++;
	}
}

UGeometryCollectionComponent* UShatterPoolSubsystem::Acquire(UGeometryCollection* Collection, USceneComponent* AttachTo, int32 MaxLevel)
{
	FShatterCollectionPool* Pool = Pools.Find(Collection);
	if (!Pool || !AttachTo) return nullptr;

	UGeometryCollectionComponent* Component = nullptr;
	while (!Component && Pool->Idle.Num() > 0)
	{
		Component = Pool->Idle.Pop();
		if (!IsValid(Component))
		{
			Component = nullptr;
			Pool->Total--;
		}
	}
	if (!Component) return nullptr;

	Component->AttachToComponent(AttachTo, FAttachmentTransformRules::SnapToTargetIncludingScale);
	Component->MaxSimulatedLevel = MaxLevel;
	Component->SetVisibility(true);

	// proxy gets made here, at the new spot
	Component->SetSimulatePhysics(true);
	return Component;
}

void UShatterPoolSubsystem::Release(UGeometryCollectionComponent* Component)
{
	if (!Component) return;

	UGeometryCollection* Collection = const_cast<UGeometryCollection*>(Component->GetRestCollection());
	FShatterCollectionPool* Pool = Collection ? Pools.Find(Collection) : nullptr;
	if (!Pool)
	{
		Component->DestroyComponent();
		return;
	}

	// engine never clears its fully decayed flag, a reused one would never report decay again so it gets replaced
	if (Component->IsFullyDecayed() || Pool->Idle.Num() >= Pool->Size)
	{
		Component->DestroyComponent();
		Pool->Total--;
		Warm(Collection, Pool->Size);
		return;
	}

	// back to unbroken, with simulate off the physics state comes back without a proxy
	Component->BodyInstance.bSimulatePhysics = false;
	Component->ResetState();
	Component->SetVisibility(false);
	Component->AttachToComponent(GetPoolRoot(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);

	Pool->Idle.Add(Component);
	Reuses++;
}

int32 UShatterPoolSubsystem::GetIdleCount(UGeometryCollection* Collection) const
{
	const FShatterCollectionPool* Pool = Pools.Find(Collection);
	return Pool ? Pool->Idle.Num() : 0;
}

UGeometryCollectionComponent* UShatterPoolSubsystem::SpawnIdle(UGeometryCollection* Collection)
{
	USceneComponent* Root = GetPoolRoot();
	if (!Root) return nullptr;

	UGeometryCollectionComponent* Component = NewObject<UGeometryCollectionComponent>(PoolActor, NAME_None, RF_Transient);
	Component->SetRestCollection(Collection);
	Component->ObjectType = EObjectStateTypeEnum::Chaos_Object_Dynamic;
	Component->SetupAttachment(Root);

	// hidden and no physics proxy until someone takes it
	Component->BodyInstance.bSimulatePhysics = false;
	Component->SetVisibility(false);
	Component->RegisterComponent();

	PoolActor->AddInstanceComponent(Component);
	return Component;
}

USceneComponent* UShatterPoolSubsystem::GetPoolRoot()
{
	if (!PoolActor)
	{
		FActorSpawnParameters Params;
		Params.Name = TEXT("ShatterPool");
		Params.ObjectFlags = RF_Transient;
		PoolActor = GetWorld()->SpawnActor<AActor>(Params);
		if (!PoolActor) return nullptr;

		USceneComponent* Root = NewObject<USceneComponent>(PoolActor, TEXT("Root"));
		Root->SetMobility(EComponentMobility::Movable);
		PoolActor->SetRootComponent(Root);
		Root->RegisterComponent();
	}
	return PoolActor->GetRootComponent();
}
