#include "Breakable/ShatterBreakableComponent.h"

#include "ShatterSmith.h"
#include "Settings/ShatterSettings.h"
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
		FTimerDelegate FieldDelegate = FTimerDelegate::CreateUObject(this, &UShatterBreakableComponent::ApplyBreakFields, Hit);
		GetWorld()->GetTimerManager().SetTimerForNextTick(FieldDelegate);
	}

	OnBroken.Broadcast(Hit);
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
	CollectionComponent->SetupAttachment(SourceMesh);
	CollectionComponent->SetRelativeTransform(FTransform::Identity);
	CollectionComponent->RegisterComponent();

	Owner->AddInstanceComponent(CollectionComponent);

	return CollectionComponent;
}

void UShatterBreakableComponent::ApplyBreakFields(FShatterHit Hit)
{
	if (!BrokenCollection) return;

	const float Radius = FMath::Max(Hit.Radius, BrokenCollection->Bounds.SphereRadius);

	URadialFalloff* StrainField = NewObject<URadialFalloff>(this);
	StrainField->SetRadialFalloff(BreakStrain, 0.f, 1.f, 0.f, Radius, Hit.Location, EFieldFalloffType::Field_FallOff_None);
	BrokenCollection->ApplyPhysicsField(true, EGeometryCollectionPhysicsTypeEnum::Chaos_ExternalClusterStrain, nullptr, StrainField);

	URadialVector* PushField = NewObject<URadialVector>(this);
	PushField->SetRadialVector(BreakImpulse, Hit.Location);
	BrokenCollection->ApplyPhysicsField(true, EGeometryCollectionPhysicsTypeEnum::Chaos_LinearVelocity, nullptr, PushField);
}
