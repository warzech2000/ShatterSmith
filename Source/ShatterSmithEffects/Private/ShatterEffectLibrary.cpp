#include "ShatterEffectLibrary.h"

#include "ShatterSmithEffects.h"
#include "ShatterAttributeSet.h"
#include "ShatterEffectData.h"
#include "ShatterGameplayEffectComponent.h"
#include "Breakable/ShatterBreakableComponent.h"
#include "Settings/ShatterFractureSettings.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameplayCueManager.h"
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

int32 UShatterEffectLibrary::ApplyEffectInRadius(UAbilitySystemComponent* SourceASC, TSubclassOf<UGameplayEffect> EffectClass, FVector Location, float Level)
{
	if (!SourceASC || !EffectClass || !SourceASC->GetWorld()) return 0;

	const UShatterEffectData* Data = UShatterGameplayEffectComponent::FindData(EffectClass.GetDefaultObject());
	if (!Data) return 0;

	if (Data->Radius <= 0.f)
	{
		UE_LOG(LogShatterEffects, Warning, TEXT("%s has no radius in its effect data, can't use it for an area"), *GetNameSafe(EffectClass));
		return 0;
	}

	//todo walls don't block it yet, and pieces that are already broken don't move
	TArray<FOverlapResult> Overlaps;
	SourceASC->GetWorld()->OverlapMultiByObjectType(Overlaps, Location, FQuat::Identity, FCollisionObjectQueryParams::AllObjects, FCollisionShape::MakeSphere(Data->Radius));

	FGameplayEffectSpecHandle Spec = SourceASC->MakeOutgoingSpec(EffectClass, Level, SourceASC->MakeEffectContext());
	int32 count = 0;

	for (const FOverlapResult& overlap : Overlaps)
	{
		// actor can be gone already if breaking the previous one did something
		AActor* Target = overlap.GetActor();
		if (!Target) continue;

		auto Breakable = Target->FindComponentByClass<UShatterBreakableComponent>();
		if (!Breakable || Breakable->IsBroken()) continue;

		// only the mesh counts, triggers can be a lot bigger
		auto Mesh = Target->FindComponentByClass<UStaticMeshComponent>();
		if (!Mesh || overlap.GetComponent() != Mesh) continue;

		FVector direction = (Mesh->Bounds.Origin - Location).GetSafeNormal();
		if (ApplyEffectSpecToBreakable(Spec, Breakable, Location, direction)) count++;
	}
	return count;
}

FGameplayTag UShatterEffectLibrary::GetCueMaterial(const FGameplayCueParameters& Parameters)
{
	FGameplayTag root = FGameplayTag::RequestGameplayTag(TEXT("Shatter.Material"));
	for (const FGameplayTag& tag : Parameters.AggregatedTargetTags)
	{
		if (tag.MatchesTag(root)) return tag;
	}
	return FGameplayTag();
}

void UShatterEffectLibrary::PlayCue(UShatterBreakableComponent* Breakable, FGameplayTag Cue, const FShatterHit& Hit, FVector Location)
{
	if (!Breakable || !Cue.IsValid()) return;

	// no hit result in here, cues would use its impact point and that's the middle of the explosion
	FGameplayCueParameters Params;
	Params.Location = Location;
	Params.Normal = -Hit.Direction;
	Params.RawMagnitude = Hit.Damage;
	Params.NormalizedMagnitude = FMath::Clamp(Hit.Damage / FMath::Max(Breakable->MaxIntegrity, 1.f), 0.f, 1.f);

	// projectiles know who shot them
	AActor* Causer = Hit.Instigator;
	Params.EffectCauser = Causer;
	Params.Instigator = Causer;
	if (Causer && Causer->GetInstigator()) Params.Instigator = Causer->GetInstigator();

	// same fallback as the damage multipliers, no material class means the default one
	auto Settings = UShatterFractureSettings::Get();
	FGameplayTag material = Breakable->MaterialClass;
	if (!Settings->MaterialClasses.Contains(material)) material = Settings->DefaultMaterialClass;
	if (material.IsValid()) Params.AggregatedTargetTags.AddTag(material);
	if (Hit.Effect.IsValid()) Params.AggregatedSourceTags.AddTag(Hit.Effect);

	//todo has to be replicated for multiplayer
	UGameplayCueManager::ExecuteGameplayCue_NonReplicated(Breakable->GetOwner(), Cue, Params);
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

		// further from the hit = less damage, same falloff as strain and push
		AActor* Owner = Breakable->GetOwner();
		UStaticMeshComponent* Mesh = Owner ? Owner->FindComponentByClass<UStaticMeshComponent>() : nullptr;
		if (Mesh && Data->Radius > 0.f && Data->Force.Falloff != EShatterFalloff::None)
		{
			float distance = FMath::Sqrt(Mesh->Bounds.GetBox().ComputeSquaredDistanceToPoint(HitResult.ImpactPoint));
			float amount = FMath::Clamp(1.f - distance / Data->Radius, 0.f, 1.f);
			if (Data->Force.Falloff == EShatterFalloff::Squared) amount *= amount;
			Damage *= amount;
		}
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
