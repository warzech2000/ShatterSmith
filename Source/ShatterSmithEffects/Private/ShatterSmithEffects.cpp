#include "ShatterSmithEffects.h"

#include "ShatterAttributeSet.h"
#include "Breakable/ShatterBreakableComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GameFramework/Actor.h"

DEFINE_LOG_CATEGORY(LogShatterEffects);

void FShatterSmithEffectsModule::StartupModule()
{
	ReadyHandle = UShatterBreakableComponent::OnReady.AddRaw(this, &FShatterSmithEffectsModule::HandleBreakableReady);
}

void FShatterSmithEffectsModule::ShutdownModule()
{
	UShatterBreakableComponent::OnReady.Remove(ReadyHandle);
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

IMPLEMENT_MODULE(FShatterSmithEffectsModule, ShatterSmithEffects)
