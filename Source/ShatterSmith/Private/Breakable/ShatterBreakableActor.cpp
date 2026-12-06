#include "Breakable/ShatterBreakableActor.h"

#include "Breakable/ShatterBreakableComponent.h"
#include "Components/StaticMeshComponent.h"

AShatterBreakableActor::AShatterBreakableActor()
{
	PrimaryActorTick.bCanEverTick = false;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(MeshComponent);

	BreakableComponent = CreateDefaultSubobject<UShatterBreakableComponent>(TEXT("Breakable"));
}
