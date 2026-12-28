#include "Breakable/ShatterBreakableComponent.h"

#include "ShatterSmith.h"
#include "ShatterStats.h"
#include "Settings/ShatterFractureSettings.h"
#include "Settings/ShatterSettings.h"
#include "Settings/ShatterPerformanceSettings.h"
#include "Budget/ShatterBudgetSubsystem.h"
#include "Breakable/ShatterDebris.h"
#include "Breakable/ShatterFreezeSubsystem.h"
#include "Breakable/ShatterPoolSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "Field/FieldSystemObjects.h"
#include "GameFramework/Actor.h"
#include "GeometryCollection/GeometryCollectionComponent.h"
#include "GeometryCollection/GeometryCollectionObject.h"
#include "TimerManager.h"

DECLARE_CYCLE_STAT(TEXT("Break"), STAT_ShatterBreak, STATGROUP_ShatterSmith);

FOnShatterReadySignature UShatterBreakableComponent::OnReady;
FOnShatterAnyHitSignature UShatterBreakableComponent::OnAnyDamaged;
FOnShatterAnyHitSignature UShatterBreakableComponent::OnAnyBroken;

UShatterBreakableComponent::UShatterBreakableComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UShatterBreakableComponent::BeginPlay()
{
	Super::BeginPlay();

	Integrity = MaxIntegrity;

	if (!Group.IsValid())
	{
		Group = UShatterSettings::Get()->DefaultGroup;
	}

	if (bListenToActorDamage)
	{
		if (AActor* Owner = GetOwner())
		{
			Owner->OnTakeAnyDamage.AddDynamic(this, &UShatterBreakableComponent::HandleTakeAnyDamage);
		}
	}

	EShatterSwapMode swapMode = GetGroupSettings().SwapMode;
	if (swapMode == EShatterSwapMode::Preloaded || swapMode == EShatterSwapMode::Pooled)
	{
		RequestLoad();
	}
	else if (!GeometryCollection.IsNull())
	{
		// loads when the player gets close so the break itself doesn't hitch, start is spread so props don't all check on the same frame
		//todo root proxy uses this too until it's done
		GetWorld()->GetTimerManager().SetTimer(StreamTimer, this, &UShatterBreakableComponent::CheckPreloadDistance, 1.f, true, FMath::FRandRange(0.1f, 1.f));
	}

	OnReady.Broadcast(this);
}

void UShatterBreakableComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Budget.IsValid())
	{
		Budget->Unregister(this);
	}
	ReleaseFrozen();

	// pooled debris belongs to the pool actor, it would outlive us
	if (Pool.IsValid() && BrokenCollection)
	{
		DestroyDebris();
	}

	if (LoadHandle.IsValid())
	{
		LoadHandle->CancelHandle();
		LoadHandle.Reset();
	}
	bBreakPending = false;

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(StreamTimer);
		World->GetTimerManager().ClearTimer(DelayTimer);
	}

	Super::EndPlay(EndPlayReason);
}

void UShatterBreakableComponent::HandleTakeAnyDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	AActor* Owner = GetOwner();
	if (!Owner) return;

	FShatterHit Hit;
	Hit.Damage = Damage;
	Hit.Location = Owner->GetActorLocation();
	Hit.Instigator = DamageCauser;

	if (DamageCauser)
	{
		Hit.Direction = (Owner->GetActorLocation() - DamageCauser->GetActorLocation()).GetSafeNormal();
	}

	ApplyHit(Hit);
}

void UShatterBreakableComponent::ApplyHit(const FShatterHit& Hit)
{
	if (bBroken || Hit.Damage <= 0.f) return;

	// 0 in the material class means immune
	FShatterHit scaledHit = Hit;
	scaledHit.Damage *= GetEffectMultiplier(Hit.Effect);
	if (scaledHit.Damage <= 0.f) return;

	Integrity = FMath::Max(Integrity - scaledHit.Damage, 0.f);

	// before OnDamaged, someone can break or destroy it in there
	OnAnyDamaged.Broadcast(this, scaledHit);
	OnDamaged.Broadcast(scaledHit, Integrity);

	if (Integrity > 0.f) return;

	if (!Hit.bUseForce || Hit.Force.Delay <= 0.f)
	{
		Break(scaledHit);
		return;
	}

	// first delayed hit wins, anything without a delay still breaks it right away
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	if (bBroken || bBreakPending || Timers.IsTimerActive(DelayTimer)) return;

	PendingHit = scaledHit;
	Timers.SetTimer(DelayTimer, this, &UShatterBreakableComponent::HandleBreakDelay, Hit.Force.Delay, false);
	RequestLoad();
}

void UShatterBreakableComponent::HandleBreakDelay()
{
	Break(PendingHit);
}

float UShatterBreakableComponent::GetEffectMultiplier(FGameplayTag Effect) const
{
	if (!Effect.IsValid()) return 1.f;

	const FShatterMaterialClass* Material = UShatterFractureSettings::Get()->FindMaterialClass(MaterialClass);
	if (!Material) return 1.f;

	// Fire.Something uses the Fire value if it has no own one
	for (FGameplayTag tag = Effect; tag.IsValid(); tag = tag.RequestDirectParent())
	{
		if (const float* Found = Material->EffectMultipliers.Find(tag)) return FMath::Max(*Found, 0.f);
	}
	return 1.f;
}

void UShatterBreakableComponent::Break(const FShatterHit& Hit)
{
	if (bBroken || bBreakPending) return;

	SCOPE_CYCLE_COUNTER(STAT_ShatterBreak);

	GetWorld()->GetTimerManager().ClearTimer(DelayTimer);

	UStaticMeshComponent* SourceMesh = FindSourceMesh();
	UGeometryCollection* Collection = GeometryCollection.Get();

	// not loaded yet, breaks as soon as it is
	if (SourceMesh && !Collection && !GeometryCollection.IsNull())
	{
		bBreakPending = true;
		PendingHit = Hit;
		Integrity = 0.f;
		RequestLoad();
		return;
	}

	if (!SourceMesh || !Collection)
	{
		UE_LOG(LogShatter, Warning, TEXT("%s can't break, geometry collection or static mesh is missing"), *GetNameSafe(GetOwner()));
		return;
	}

	bBroken = true;
	Integrity = 0.f;

	GetWorld()->GetTimerManager().ClearTimer(StreamTimer);

	if (PreloadedCollection)
	{
		BrokenCollection = PreloadedCollection;
		PreloadedCollection = nullptr;

		// max level is read when physics starts, quality could have changed since it was spawned
		BrokenCollection->MaxSimulatedLevel = UShatterPerformanceSettings::Get()->GetActivePreset().MaxFractureLevel;
		BrokenCollection->SetVisibility(true);
		BrokenCollection->SetSimulatePhysics(true);
	}
	else
	{
		int32 maxLevel = UShatterPerformanceSettings::Get()->GetActivePreset().MaxFractureLevel;
		UShatterPoolSubsystem* PoolSystem = GetGroupSettings().SwapMode == EShatterSwapMode::Pooled ? GetWorld()->GetSubsystem<UShatterPoolSubsystem>() : nullptr;
		if (PoolSystem)
		{
			BrokenCollection = PoolSystem->Acquire(Collection, SourceMesh, maxLevel);
		}

		if (BrokenCollection)
		{
			Pool = PoolSystem;
		}
		else
		{
			// pool ran dry or isn't used, this one just gets destroyed later
			BrokenCollection = SpawnCollection(Collection, SourceMesh, true);
		}
	}

	SourceMesh->SetVisibility(false);
	SourceMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	if (BrokenCollection)
	{
		Budget = GetWorld()->GetSubsystem<UShatterBudgetSubsystem>();
		if (Budget.IsValid())
		{
			Budget->Register(this, BrokenCollection);
		}

		EShatterDebrisMode mode = FShatterDebris::Setup(BrokenCollection, GetGroupSettings(), UShatterPerformanceSettings::Get()->GetActivePreset());
		if (mode == EShatterDebrisMode::RemoveOnSleep)
		{
			GetWorld()->GetTimerManager().SetTimer(SleepTimer, this, &UShatterBreakableComponent::ApplySleepTimes, 0.1f, true);
		}
		else if (mode == EShatterDebrisMode::FreezeToInstances)
		{
			BreakTime = GetWorld()->GetTimeSeconds();
			GetWorld()->GetTimerManager().SetTimer(FreezeTimer, this, &UShatterBreakableComponent::CheckFreeze, 0.5f, true);
		}
		BrokenCollection->OnFullyDecayedEvent.AddDynamic(this, &UShatterBreakableComponent::HandleFullyDecayed);

		FTimerDelegate FieldDelegate = FTimerDelegate::CreateUObject(this, &UShatterBreakableComponent::ApplyBreakFields, Hit);
		GetWorld()->GetTimerManager().SetTimerForNextTick(FieldDelegate);
	}

	OnAnyBroken.Broadcast(this, Hit);
	OnBroken.Broadcast(Hit);
}

void UShatterBreakableComponent::RemoveDebris(bool bFadeOut)
{
	ReleaseFrozen();

	if (!BrokenCollection) return;

	if (Budget.IsValid())
	{
		Budget->Unregister(this);
	}

	FTimerManager& Timers = GetWorld()->GetTimerManager();
	Timers.ClearTimer(SleepTimer);
	Timers.ClearTimer(FreezeTimer);

	if (bFadeOut)
	{
		if (Timers.IsTimerActive(RemoveTimer)) return;

		// pieces shrink first, component goes when they are gone
		FShatterDebris::ShrinkAll(BrokenCollection, 0.5f);
		Timers.SetTimer(RemoveTimer, this, &UShatterBreakableComponent::DestroyDebris, 0.6f, false);
		return;
	}

	DestroyDebris();
}

void UShatterBreakableComponent::DestroyDebris()
{
	GetWorld()->GetTimerManager().ClearTimer(RemoveTimer);

	if (BrokenCollection)
	{
		BrokenCollection->OnFullyDecayedEvent.RemoveAll(this);

		if (Pool.IsValid())
		{
			Pool->Release(BrokenCollection);
		}
		else
		{
			BrokenCollection->DestroyComponent();
		}
		BrokenCollection = nullptr;
	}
	Pool = nullptr;
}

void UShatterBreakableComponent::HandleFullyDecayed()
{
	RemoveDebris(false);
}

void UShatterBreakableComponent::ApplySleepTimes()
{
	float lifetime = FShatterDebris::GetLifetime(GetGroupSettings(), UShatterPerformanceSettings::Get()->GetActivePreset());
	if (FShatterDebris::ApplySleepTimes(BrokenCollection, lifetime))
	{
		GetWorld()->GetTimerManager().ClearTimer(SleepTimer);
	}
}

void UShatterBreakableComponent::CheckFreeze()
{
	if (!BrokenCollection)
	{
		GetWorld()->GetTimerManager().ClearTimer(FreezeTimer);
		return;
	}

	// waits for everything to sleep, lifetime is the longest it waits
	float lifetime = FShatterDebris::GetLifetime(GetGroupSettings(), UShatterPerformanceSettings::Get()->GetActivePreset());
	bool bTimeUp = GetWorld()->GetTimeSeconds() - BreakTime >= lifetime;
	if (!bTimeUp && !FShatterDebris::IsSettled(BrokenCollection)) return;

	GetWorld()->GetTimerManager().ClearTimer(FreezeTimer);

	Freezer = GetWorld()->GetSubsystem<UShatterFreezeSubsystem>();
	if (Freezer.IsValid())
	{
		FrozenDebris = Freezer->Freeze(BrokenCollection);
	}

	if (FrozenDebris == INDEX_NONE)
	{
		RemoveDebris(true);
		return;
	}

	// instances took over, the collection can go right away
	if (Budget.IsValid())
	{
		Budget->Unregister(this);
	}
	DestroyDebris();
}

void UShatterBreakableComponent::ReleaseFrozen()
{
	if (FrozenDebris == INDEX_NONE) return;

	if (Freezer.IsValid())
	{
		Freezer->Release(FrozenDebris);
	}
	FrozenDebris = INDEX_NONE;
}

const FShatterGroupSettings& UShatterBreakableComponent::GetGroupSettings() const
{
	if (bOverrideGroupSettings) return GroupOverride;

	return UShatterPerformanceSettings::Get()->GetGroupOrDefault(Group);
}

UStaticMeshComponent* UShatterBreakableComponent::FindSourceMesh() const
{
	AActor* Owner = GetOwner();
	if (!Owner) return nullptr;

	return Owner->FindComponentByClass<UStaticMeshComponent>();
}

UGeometryCollectionComponent* UShatterBreakableComponent::SpawnCollection(UGeometryCollection* Collection, UStaticMeshComponent* SourceMesh, bool bSimulate)
{
	AActor* Owner = GetOwner();
	if (!Owner) return nullptr;

	UGeometryCollectionComponent* CollectionComponent = NewObject<UGeometryCollectionComponent>(Owner, TEXT("BrokenCollection"));
	CollectionComponent->SetRestCollection(Collection);
	CollectionComponent->ObjectType = EObjectStateTypeEnum::Chaos_Object_Dynamic;

	// deeper levels are never made on the solver, so low quality gets bigger chunks
	CollectionComponent->MaxSimulatedLevel = UShatterPerformanceSettings::Get()->GetActivePreset().MaxFractureLevel;
	CollectionComponent->SetupAttachment(SourceMesh);
	CollectionComponent->SetRelativeTransform(FTransform::Identity);

	// without simulate the GC makes no physics proxy, it gets one on SetSimulatePhysics(true)
	CollectionComponent->BodyInstance.bSimulatePhysics = bSimulate;
	CollectionComponent->SetVisibility(bSimulate);
	CollectionComponent->RegisterComponent();

	Owner->AddInstanceComponent(CollectionComponent);

	return CollectionComponent;
}

void UShatterBreakableComponent::RequestLoad()
{
	if (LoadHandle.IsValid() || GeometryCollection.IsNull()) return;

	// asset manager isn't there in some setups, a local one is enough then
	static FStreamableManager FallbackStreamable;
	FStreamableManager& Streamable = UAssetManager::IsInitialized() ? UAssetManager::GetStreamableManager() : FallbackStreamable;

	LoadHandle = Streamable.RequestAsyncLoad(GeometryCollection.ToSoftObjectPath(), FStreamableDelegate::CreateUObject(this, &UShatterBreakableComponent::HandleCollectionLoaded));
}

void UShatterBreakableComponent::HandleCollectionLoaded()
{
	UGeometryCollection* Collection = GeometryCollection.Get();
	if (!Collection)
	{
		UE_LOG(LogShatter, Warning, TEXT("%s couldn't load %s"), *GetNameSafe(GetOwner()), *GeometryCollection.ToString());
		// no more distance tries, only a new hit tries again
		bBreakPending = false;
		LoadHandle.Reset();
		if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(StreamTimer);
		return;
	}

	if (bBreakPending)
	{
		bBreakPending = false;
		Break(PendingHit);
		return;
	}

	if (!bBroken && GetGroupSettings().SwapMode == EShatterSwapMode::Pooled)
	{
		if (UShatterPoolSubsystem* PoolSystem = GetWorld()->GetSubsystem<UShatterPoolSubsystem>())
		{
			PoolSystem->Warm(Collection, GetGroupSettings().PoolSize);
		}
	}

	if (!bBroken && !PreloadedCollection && GetGroupSettings().SwapMode == EShatterSwapMode::Preloaded)
	{
		if (UStaticMeshComponent* SourceMesh = FindSourceMesh())
		{
			PreloadedCollection = SpawnCollection(Collection, SourceMesh, false);
		}
	}
}

void UShatterBreakableComponent::CheckPreloadDistance()
{
	UWorld* World = GetWorld();
	if (bBroken || !World || !GetOwner())
	{
		if (World) World->GetTimerManager().ClearTimer(StreamTimer);
		return;
	}

	UShatterBudgetSubsystem* BudgetSystem = World->GetSubsystem<UShatterBudgetSubsystem>();
	FVector view;
	if (!BudgetSystem || !BudgetSystem->GetViewLocation(view)) return;

	float distance = UShatterPerformanceSettings::Get()->PreloadDistance;
	double distSq = FVector::DistSquared(view, GetOwner()->GetActorLocation());

	if (distSq < FMath::Square(distance))
	{
		RequestLoad();
	}
	// lets go a bit further out so it doesn't flip at the edge
	else if (LoadHandle.IsValid() && !bBreakPending && !World->GetTimerManager().IsTimerActive(DelayTimer) && distSq > FMath::Square(distance * 1.25f))
	{
		LoadHandle->ReleaseHandle();
		LoadHandle.Reset();
	}
}

void UShatterBreakableComponent::ApplyBreakFields(FShatterHit Hit)
{
	if (!BrokenCollection) return;

	if (!BrokenCollection->GetPhysicsProxy())
	{
		UE_LOG(LogShatter, Warning, TEXT("%s can't apply break fields, geometry collection has no physics state"), *GetNameSafe(GetOwner()));
		return;
	}

	if (Hit.bUseForce)
	{
		ApplyForce(Hit);
		return;
	}

	const FBoxSphereBounds& Bounds = BrokenCollection->Bounds;
	const FVector Origin = FVector::Dist(Hit.Location, Bounds.Origin) <= Bounds.SphereRadius ? Hit.Location : Bounds.Origin;
	const float Radius = FMath::Max(Hit.Radius, Bounds.SphereRadius * 2.f);

	URadialFalloff* StrainField = NewObject<URadialFalloff>(this);
	StrainField->SetRadialFalloff(BreakStrain, 0.f, 1.f, 0.f, Radius, Origin, EFieldFalloffType::Field_FallOff_None);
	BrokenCollection->ApplyPhysicsField(true, EGeometryCollectionPhysicsTypeEnum::Chaos_ExternalClusterStrain, nullptr, StrainField);

	URadialVector* PushField = NewObject<URadialVector>(this);
	PushField->SetRadialVector(BreakImpulse, Origin);
	BrokenCollection->ApplyPhysicsField(true, EGeometryCollectionPhysicsTypeEnum::Chaos_LinearVelocity, nullptr, PushField);
}

static EFieldFalloffType GetFieldFalloff(EShatterFalloff Falloff)
{
	if (Falloff == EShatterFalloff::Linear) return EFieldFalloffType::Field_Falloff_Linear;
	if (Falloff == EShatterFalloff::Squared) return EFieldFalloffType::Field_Falloff_Squared;
	return EFieldFalloffType::Field_FallOff_None;
}

void UShatterBreakableComponent::ApplyForce(const FShatterHit& Hit)
{
	const FShatterForce& Force = Hit.Force;
	FBoxSphereBounds bounds = BrokenCollection->Bounds;

	// explosions can start outside, strain has to start on the object itself
	FVector hitPoint = bounds.GetBox().GetClosestPointTo(Hit.Location);
	float radius = Hit.Radius > 0.f ? Hit.Radius : bounds.SphereRadius * 2.f;
	float strain = Force.Strain * GetEffectMultiplier(Hit.Effect);

	URadialFalloff* StrainField = NewObject<URadialFalloff>(this);
	StrainField->SetRadialFalloff(strain, 0.f, 1.f, 0.f, radius, hitPoint, GetFieldFalloff(Force.Falloff));
	BrokenCollection->ApplyPhysicsField(true, EGeometryCollectionPhysicsTypeEnum::Chaos_ExternalClusterStrain, nullptr, StrainField);

	// small radius can miss every piece, the closest one always cracks so it never stays whole
	int32 root = BrokenCollection->GetRootIndex();
	BrokenCollection->ApplyExternalStrain(root, hitPoint, 0.f, 0, 1.f, FMath::Max(strain, BreakStrain));

	GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &UShatterBreakableComponent::PushPieces, Hit, 10));

	if (Force.CrumbleChance > 0.f && FMath::FRand() <= Force.CrumbleChance)
	{
		Crumble(BrokenCollection->MaxSimulatedLevel);
	}
}

void UShatterBreakableComponent::PushPieces(FShatterHit Hit, int32 TriesLeft)
{
	if (!BrokenCollection) return;

	// pushing before it cracks counts twice, once for the whole object and once for the piece
	if (!BrokenCollection->IsRootBroken() && TriesLeft > 0)
	{
		GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &UShatterBreakableComponent::PushPieces, Hit, TriesLeft - 1));
		return;
	}

	const FShatterForce& Force = Hit.Force;
	float speed = Force.PieceVelocity;
	float mass = BrokenCollection->GetMass();
	if (mass > 0.f) speed += Force.Impulse / mass;
	if (speed <= 0.f) return;

	UFieldNodeBase* Push = nullptr;
	if (Force.PushMode == EShatterPushMode::HitDirection && !Hit.Direction.IsNearlyZero())
	{
		Push = NewObject<UUniformVector>(this)->SetUniformVector(speed, Hit.Direction.GetSafeNormal());
	}
	else
	{
		Push = NewObject<URadialVector>(this)->SetRadialVector(speed, Hit.Location);
	}

	if (Hit.Radius > 0.f)
	{
		URadialFalloff* PushFalloff = NewObject<URadialFalloff>(this);
		PushFalloff->SetRadialFalloff(1.f, 0.f, 1.f, 0.f, Hit.Radius, Hit.Location, GetFieldFalloff(Force.Falloff));

		Push = NewObject<UOperatorField>(this)->SetOperatorField(1.f, PushFalloff, Push, EFieldOperationType::Field_Multiply);
	}

	// only loose pieces, the part that is still in one chunk doesn't get pushed
	UFieldSystemMetaDataProcessingResolution* LooseOnly = NewObject<UFieldSystemMetaDataProcessingResolution>(this);
	LooseOnly->SetMetaDataaProcessingResolutionType(EFieldResolutionType::Field_Resolution_DisabledParents);
	BrokenCollection->ApplyPhysicsField(true, EGeometryCollectionPhysicsTypeEnum::Chaos_LinearVelocity, LooseOnly, Push);
}

void UShatterBreakableComponent::Crumble(int32 LevelsLeft)
{
	if (!BrokenCollection || LevelsLeft <= 0) return;

	// engine only opens one level per call, so go again next tick for the smaller ones
	BrokenCollection->CrumbleActiveClusters();
	GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &UShatterBreakableComponent::Crumble, LevelsLeft - 1));
}
