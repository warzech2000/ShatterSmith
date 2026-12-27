#include "ShatterEffectLibrary.h"

#include "ShatterSmithEffects.h"
#include "ShatterAttributeSet.h"
#include "ShatterEffectData.h"
#include "ShatterGameplayEffectComponent.h"
#include "Breakable/ShatterBreakableComponent.h"
#include "AbilitySystemComponent.h"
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

	// most hits have a trace, overlaps don't
	FVector direction = (Hit.TraceEnd - Hit.TraceStart).GetSafeNormal();
	if (direction.IsNearlyZero()) direction = -Hit.ImpactNormal;

	FGameplayEffectSpecHandle Spec = SourceASC->MakeOutgoingSpec(EffectClass, Level, SourceASC->MakeEffectContext());
	return ApplyEffectSpecToBreakable(Spec, Breakable, Hit.ImpactPoint, direction);
}

bool UShatterEffectLibrary::ApplyEffectSpecToBreakable(const FGameplayEffectSpecHandle& Spec, UShatterBreakableComponent* Breakable, FVector Location, FVector Direction)
{
	if (!Spec.IsValid() || !Breakable || Breakable->IsBroken()) return false;

	const FGameplayEffectSpec& effect = *Spec.Data;
	const UShatterEffectData* Data = UShatterGameplayEffectComponent::FindData(effect.Def);
	if (!Data) return false;

	//todo full path when the group uses the ability system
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

	FShatterHit Hit = Data->MakeHit(Location, Direction, effect.GetContext().GetEffectCauser());
	Hit.Damage = oldIntegrity - integrity;
	Hit.Force.Strain *= FMath::Max(strainScale, 0.f);
	if (Hit.Damage <= 0.f) return false;

	Breakable->ApplyHit(Hit);
	return true;
}
