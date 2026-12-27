#include "ShatterAttributeSet.h"

#include "ShatterEffectLibrary.h"
#include "Breakable/ShatterBreakableComponent.h"
#include "AbilitySystemComponent.h"
#include "Engine/HitResult.h"
#include "GameFramework/Actor.h"
#include "GameplayEffect.h"
#include "GameplayEffectExtension.h"

UShatterAttributeSet::UShatterAttributeSet()
	: Integrity(100.f)
	, StrainScale(1.f)
{
}

void UShatterAttributeSet::Setup(UShatterBreakableComponent* InBreakable, UAbilitySystemComponent* ASC)
{
	if (!InBreakable || !ASC || Breakable.IsValid()) return;

	Breakable = InBreakable;
	InBreakable->OnDamaged.AddDynamic(this, &UShatterAttributeSet::HandleDamaged);
	InBreakable->OnBroken.AddDynamic(this, &UShatterAttributeSet::HandleBroken);

	ASC->OnGameplayEffectAppliedDelegateToSelf.AddUObject(this, &UShatterAttributeSet::HandleEffectApplied);
	ASC->OnPeriodicGameplayEffectExecuteDelegateOnSelf.AddUObject(this, &UShatterAttributeSet::HandleEffectApplied);

	SyncIntegrity();
}

void UShatterAttributeSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	// integrity can go below 0 for a moment, material multiplier needs the whole damage
	if (Attribute != GetIntegrityAttribute()) NewValue = FMath::Max(NewValue, 0.f);
}

void UShatterAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	if (Attribute != GetIntegrityAttribute()) NewValue = FMath::Max(NewValue, 0.f);
}

bool UShatterAttributeSet::PreGameplayEffectExecute(FGameplayEffectModCallbackData& Data)
{
	OldIntegrity = Integrity.GetBaseValue();
	return true;
}

void UShatterAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	if (Data.EvaluatedData.Attribute == GetIntegrityAttribute())
	{
		PendingDamage += OldIntegrity - Integrity.GetBaseValue();
	}
}

void UShatterAttributeSet::HandleEffectApplied(UAbilitySystemComponent* Source, const FGameplayEffectSpec& Spec, FActiveGameplayEffectHandle Handle)
{
	// called after all modifiers, so damage and strain go out as one hit
	float damage = PendingDamage;
	float scale = StrainScale.GetCurrentValue();
	PendingDamage = 0.f;

	// base is only for this hit, a duration effect can still keep the strain higher for longer
	UAbilitySystemComponent* ASC = GetOwningAbilitySystemComponent();
	if (ASC && StrainScale.GetBaseValue() != 1.f) ASC->SetNumericAttributeBase(GetStrainScaleAttribute(), 1.f);

	if (damage == 0.f || !Breakable.IsValid() || !Breakable->GetOwner()) return;

	if (damage > 0.f)
	{
		FGameplayEffectContextHandle Context = Spec.GetContext();
		FHitResult HitResult;
		if (Context.GetHitResult())
		{
			HitResult = *Context.GetHitResult();
		}
		else
		{
			// applied without a hit, same as normal actor damage
			FVector center = Breakable->GetOwner()->GetActorLocation();
			AActor* Causer = Context.GetEffectCauser();
			HitResult.ImpactPoint = Context.HasOrigin() ? Context.GetOrigin() : center;
			HitResult.TraceStart = Context.HasOrigin() ? Context.GetOrigin() : Causer ? Causer->GetActorLocation() : center;
			HitResult.TraceEnd = center;
		}
		UShatterEffectLibrary::SendHit(Breakable.Get(), Spec, HitResult, damage, scale);
	}

	// immune or healed, breakable didn't change so the attribute goes back
	SyncIntegrity();
}

void UShatterAttributeSet::HandleDamaged(const FShatterHit& Hit, float IntegrityLeft)
{
	SyncIntegrity();
}

void UShatterAttributeSet::HandleBroken(const FShatterHit& Hit)
{
	SyncIntegrity();
}

void UShatterAttributeSet::SyncIntegrity()
{
	UAbilitySystemComponent* ASC = GetOwningAbilitySystemComponent();
	if (!ASC || !Breakable.IsValid()) return;

	ASC->SetNumericAttributeBase(GetIntegrityAttribute(), Breakable->GetIntegrity());
}
