#include "ShatterEffectLibrary.h"

#include "ShatterSmithEffects.h"
#include "ShatterAttributeSet.h"
#include "ShatterEffectData.h"
#include "ShatterGameplayEffectComponent.h"
#include "Breakable/ShatterBreakableComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/HitResult.h"
#include "GameFramework/Actor.h"
#include "GameplayEffect.h"
#include "GameplayEffectAggregator.h"

bool UShatterEffectLibrary::ApplyEffectToBreakable(UAbilitySystemComponent* SourceASC, TSubclassOf<UGameplayEffect> EffectClass, const FHitResult& Hit, float Level)
{
	if (!SourceASC || !EffectClass) return false;

	AActor* Target = Hit.GetActor();
	if (!Target) return false;

	auto Breakable = Target->FindComponentByClass<UShatterBreakableComponent>();
	if (!Breakable || Breakable->IsBroken()) return false;

	FGameplayEffectSpecHandle Spec = SourceASC->MakeOutgoingSpec(EffectClass, Level, SourceASC->MakeEffectContext());
	return ApplySpec(Spec, Breakable, Hit);
}

bool UShatterEffectLibrary::ApplyEffectSpecToBreakable(const FGameplayEffectSpecHandle& Spec, UShatterBreakableComponent* Breakable, FVector Location, FVector Direction)
{
	if (!Breakable) return false;

	FHitResult HitResult;
	HitResult.HitObjectHandle = FActorInstanceHandle(Breakable->GetOwner());
	HitResult.Location = Location;
	HitResult.ImpactPoint = Location;
	HitResult.TraceStart = Location - Direction;
	HitResult.TraceEnd = Location + Direction;
	return ApplySpec(Spec, Breakable, HitResult);
}

void UShatterEffectLibrary::SendHit(UShatterBreakableComponent* Breakable, const FGameplayEffectSpec& Spec, const FHitResult& HitResult, float Damage, float StrainScale)
{
	// most hits have a trace, overlaps don't
	FVector direction = (HitResult.TraceEnd - HitResult.TraceStart).GetSafeNormal();
	if (direction.IsNearlyZero()) direction = -HitResult.ImpactNormal;

	AActor* Causer = Spec.GetContext().GetEffectCauser();

	FShatterHit Hit;
	if (const UShatterEffectData* Data = UShatterGameplayEffectComponent::FindData(Spec.Def))
	{
		Hit = Data->MakeHit(HitResult.ImpactPoint, direction, Causer);
		Hit.Force.Strain *= FMath::Max(StrainScale, 0.f);
	}
	else
	{
		// any other effect can still take integrity, that's plain damage
		Hit.Location = HitResult.ImpactPoint;
		Hit.Direction = direction;
		Hit.Instigator = Causer;
	}
	Hit.Damage = Damage;

	Breakable->ApplyHit(Hit);
}

bool UShatterEffectLibrary::ApplySpec(const FGameplayEffectSpecHandle& Spec, UShatterBreakableComponent* Breakable, const FHitResult& HitResult)
{
	if (!Spec.IsValid() || !Breakable || Breakable->IsBroken()) return false;

	const FGameplayEffectSpec& effect = *Spec.Data;
	if (!UShatterGameplayEffectComponent::FindData(effect.Def)) return false;

	UAbilitySystemComponent* TargetASC = nullptr;
	if (Breakable->GetGroupSettings().bUseAbilitySystem)
	{
		TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Breakable->GetOwner());
	}

	if (TargetASC && TargetASC->GetSet<UShatterAttributeSet>())
	{
		// own context, the same spec can go to more breakables and each one has a different hit
		FGameplayEffectSpec targetSpec = effect;
		targetSpec.DuplicateEffectContext();
		targetSpec.GetContext().AddHitResult(HitResult, true);
		return TargetASC->ApplyGameplayEffectSpecToSelf(targetSpec).WasSuccessfullyApplied();
	}

	if (effect.Def->Executions.Num() > 0)
	{
		UE_LOG(LogShatterEffects, Warning, TEXT("%s has executions, they don't run on breakables without an ability system"), *GetNameSafe(effect.Def));
	}

	float oldIntegrity = Breakable->GetIntegrity();
	float integrity = oldIntegrity;
	float strainScale = 1.f;

	// same math as an instant effect on a real ability system, just without one. Duration is ignored
	for (const FGameplayModifierInfo& mod : effect.Def->Modifiers)
	{
		bool bIntegrity = mod.Attribute == UShatterAttributeSet::GetIntegrityAttribute();
		bool bStrain = mod.Attribute == UShatterAttributeSet::GetStrainScaleAttribute();
		if (!bIntegrity && !bStrain) continue;

		// breakable has no tags of its own yet
		if (!mod.SourceTags.RequirementsMet(effect.CapturedSourceTags.GetActorTags())) continue;
		if (!mod.TargetTags.RequirementsMet(FGameplayTagContainer())) continue;

		float value = 0.f;
		if (!mod.ModifierMagnitude.AttemptCalculateMagnitude(effect, value))
		{
			UE_LOG(LogShatterEffects, Warning, TEXT("%s can't get the value for %s, is the source missing an attribute?"), *GetNameSafe(effect.Def), *mod.Attribute.GetName());
			continue;
		}

		if (bIntegrity) integrity = FAggregator::StaticExecModOnBaseValue(integrity, mod.ModifierOp, value);
		else strainScale = FAggregator::StaticExecModOnBaseValue(strainScale, mod.ModifierOp, value);
	}

	float damage = oldIntegrity - integrity;
	if (damage <= 0.f) return false;

	SendHit(Breakable, effect, HitResult, damage, strainScale);
	return true;
}
