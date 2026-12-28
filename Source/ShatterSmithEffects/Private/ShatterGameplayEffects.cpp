#include "ShatterGameplayEffects.h"

#include "ShatterAttributeSet.h"
#include "ShatterEffectTags.h"
#include "ShatterGameplayEffectComponent.h"
#include "ShatterTags.h"

UShatterKineticData::UShatterKineticData()
{
	Effect = ShatterTags::Effect_Kinetic;
	Radius = 100.f;

	// pieces need 500k to come off, so 2/3 of the radius cracks and the rest falls as one chunk
	Force.Strain = 1500000.f;
	Force.Falloff = EShatterFalloff::Linear;
	Force.PushMode = EShatterPushMode::HitDirection;
	Force.PieceVelocity = 500.f;

	HitCue = ShatterEffectTags::GameplayCue_Kinetic_Hit;
	BreakCue = ShatterEffectTags::GameplayCue_Kinetic_Break;
}

UShatterExplosiveData::UShatterExplosiveData()
{
	Effect = ShatterTags::Effect_Explosive;
	Radius = 500.f;

	Force.Strain = 2500000.f;
	Force.Falloff = EShatterFalloff::Linear;
	Force.PushMode = EShatterPushMode::Outward;
	Force.PieceVelocity = 1000.f;
	Force.CrumbleChance = 0.25f;

	HitCue = ShatterEffectTags::GameplayCue_Explosive_Hit;
	BreakCue = ShatterEffectTags::GameplayCue_Explosive_Break;
}

static FGameplayModifierInfo MakeDamage(float Damage)
{
	FGameplayModifierInfo mod;
	mod.Attribute = UShatterAttributeSet::GetIntegrityAttribute();
	mod.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(-Damage));
	return mod;
}

UShatterKineticEffect::UShatterKineticEffect()
{
	Modifiers.Add(MakeDamage(40.f));

	auto Shatter = CreateDefaultSubobject<UShatterGameplayEffectComponent>(TEXT("ShatterEffect"));
	Shatter->EffectData = GetMutableDefault<UShatterKineticData>();
	GEComponents.Add(Shatter);
}

UShatterExplosiveEffect::UShatterExplosiveEffect()
{
	Modifiers.Add(MakeDamage(200.f));

	auto Shatter = CreateDefaultSubobject<UShatterGameplayEffectComponent>(TEXT("ShatterEffect"));
	Shatter->EffectData = GetMutableDefault<UShatterExplosiveData>();
	GEComponents.Add(Shatter);
}
