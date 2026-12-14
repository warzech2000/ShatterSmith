#include "Breakable/ShatterBreakableComponent.h"

#include "ShatterSmith.h"
#include "Settings/ShatterSettings.h"
#include "Settings/ShatterPerformanceSettings.h"
#include "Budget/ShatterBudgetSubsystem.h"
#include "Breakable/ShatterDebris.h"
#include "Breakable/ShatterFreezeSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Field/FieldSystemObjects.h"
#include "GameFramework/Actor.h"
#include "GeometryCollection/GeometryCollectionComponent.h"
#include "GeometryCollection/GeometryCollectionObject.h"
#include "TimerManager.h"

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
}

void UShatterBreakableComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Budget.IsValid())
	{
		Budget->Unregister(this);
	}
	ReleaseFrozen();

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

	Integrity = FMath::Max(Integrity - Hit.Damage, 0.f);
	OnDamaged.Broadcast(Hit, Integrity);

	if (Integrity <= 0.f)
	{
		Break(Hit);
	}
}

void UShatterBreakableComponent::Break(const FShatterHit& Hit)
{
	if (bBroken) return;

	UStaticMeshComponent* SourceMesh = FindSourceMesh();
	UGeometryCollection* Collection = GeometryCollection.LoadSynchronous();

	if (!SourceMesh || !Collection)
	{
		UE_LOG(LogShatter, Warning, TEXT("%s can't break, geometry collection or static mesh is missing"), *GetNameSafe(GetOwner()));
		return;
	}

	bBroken = true;
	Integrity = 0.f;

	BrokenCollection = SpawnCollection(Collection, SourceMesh);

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
		BrokenCollection->DestroyComponent();
		BrokenCollection = nullptr;
	}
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

UGeometryCollectionComponent* UShatterBreakableComponent::SpawnCollection(UGeometryCollection* Collection, UStaticMeshComponent* SourceMesh)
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
	CollectionComponent->RegisterComponent();

	Owner->AddInstanceComponent(CollectionComponent);

	return CollectionComponent;
}

void UShatterBreakableComponent::ApplyBreakFields(FShatterHit Hit)
{
	if (!BrokenCollection) return;

	if (!BrokenCollection->GetPhysicsProxy())
	{
		UE_LOG(LogShatter, Warning, TEXT("%s can't apply break fields, geometry collection has no physics state"), *GetNameSafe(GetOwner()));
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
