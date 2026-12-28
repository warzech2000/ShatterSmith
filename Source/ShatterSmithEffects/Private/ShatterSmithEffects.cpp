#include "ShatterSmithEffects.h"

#include "ShatterAttributeSet.h"
#include "ShatterEffectLibrary.h"
#include "Breakable/ShatterBreakableComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"

DEFINE_LOG_CATEGORY(LogShatterEffects);

void FShatterSmithEffectsModule::StartupModule()
{
	ReadyHandle = UShatterBreakableComponent::OnReady.AddRaw(this, &FShatterSmithEffectsModule::HandleBreakableReady);
	DamagedHandle = UShatterBreakableComponent::OnAnyDamaged.AddRaw(this, &FShatterSmithEffectsModule::HandleDamaged);
	BrokenHandle = UShatterBreakableComponent::OnAnyBroken.AddRaw(this, &FShatterSmithEffectsModule::HandleBroken);
}

void FShatterSmithEffectsModule::ShutdownModule()
{
	UShatterBreakableComponent::OnReady.Remove(ReadyHandle);
	UShatterBreakableComponent::OnAnyDamaged.Remove(DamagedHandle);
	UShatterBreakableComponent::OnAnyBroken.Remove(BrokenHandle);
}

void FShatterSmithEffectsModule::HandleBreakableReady(UShatterBreakableComponent* Breakable)
{
	// most breakables stop here and stay without an ability system
	if (!Breakable->GetGroupSettings().bUseAbilitySystem) return;

	AActor* Owner = Breakable->GetOwner();
	if (!Owner) return;

	// enemies can already have their own one
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Owner);
	if (!ASC)
	{
		ASC = NewObject<UAbilitySystemComponent>(Owner, TEXT("ShatterAbilitySystem"));
		ASC->RegisterComponent();
		Owner->AddInstanceComponent(ASC);
	}

	auto Attributes = const_cast<UShatterAttributeSet*>(ASC->GetSet<UShatterAttributeSet>());
	if (!Attributes)
	{
		Attributes = NewObject<UShatterAttributeSet>(ASC->GetOwner());
		ASC->AddAttributeSetSubobject(Attributes);
	}
	Attributes->Setup(Breakable, ASC);
}

void FShatterSmithEffectsModule::HandleDamaged(UShatterBreakableComponent* Breakable, const FShatterHit& Hit)
{
	if (!Hit.HitCue.IsValid() || !Breakable->GetOwner()) return;

	// explosions start somewhere else, the cue should be on the object
	FVector location = Hit.Location;
	auto Mesh = Breakable->GetOwner()->FindComponentByClass<UStaticMeshComponent>();
	if (Mesh) location = Mesh->Bounds.GetBox().GetClosestPointTo(Hit.Location);

	UShatterEffectLibrary::PlayCue(Breakable, Hit.HitCue, Hit, location);
}

void FShatterSmithEffectsModule::HandleBroken(UShatterBreakableComponent* Breakable, const FShatterHit& Hit)
{
	if (!Hit.BreakCue.IsValid() || !Breakable->GetOwner()) return;

	// whole object breaks, so this one goes in the middle
	FVector location = Hit.Location;
	auto Mesh = Breakable->GetOwner()->FindComponentByClass<UStaticMeshComponent>();
	if (Mesh) location = Mesh->Bounds.Origin;

	UShatterEffectLibrary::PlayCue(Breakable, Hit.BreakCue, Hit, location);
}

IMPLEMENT_MODULE(FShatterSmithEffectsModule, ShatterSmithEffects)
