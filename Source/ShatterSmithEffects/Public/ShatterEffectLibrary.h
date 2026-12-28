#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GameplayEffectTypes.h"
#include "ShatterEffectLibrary.generated.h"

class UAbilitySystemComponent;
class UGameplayEffect;
class UShatterBreakableComponent;
struct FGameplayEffectSpec;
struct FShatterHit;

UCLASS()
class SHATTERSMITHEFFECTS_API UShatterEffectLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// hits the breakable from the hit result, false when there is none or the effect isn't made for breakables
	UFUNCTION(BlueprintCallable, Category = "ShatterSmith")
	static bool ApplyEffectToBreakable(UAbilitySystemComponent* SourceASC, TSubclassOf<UGameplayEffect> EffectClass, const FHitResult& Hit, float Level = 1.f);

	// for set by caller values or when there is no hit result, the same spec can be used on more breakables
	UFUNCTION(BlueprintCallable, Category = "ShatterSmith")
	static bool ApplyEffectSpecToBreakable(const FGameplayEffectSpecHandle& Spec, UShatterBreakableComponent* Breakable, FVector Location, FVector Direction);

	// explosions, hits every breakable inside the radius from the effect data. Returns how many it hit
	UFUNCTION(BlueprintCallable, Category = "ShatterSmith")
	static int32 ApplyEffectInRadius(UAbilitySystemComponent* SourceASC, TSubclassOf<UGameplayEffect> EffectClass, FVector Location, float Level = 1.f);

	// what the breakable is made of, works in every cue that a breakable plays
	UFUNCTION(BlueprintPure, Category = "ShatterSmith")
	static FGameplayTag GetCueMaterial(const FGameplayCueParameters& Parameters);

	// nothing happens when the tag is empty or there is no cue for it
	static void PlayCue(UShatterBreakableComponent* Breakable, FGameplayTag Cue, const FShatterHit& Hit, FVector Location);

	// both paths end here, with and without an ability system on the breakable
	static void SendHit(UShatterBreakableComponent* Breakable, const FGameplayEffectSpec& Spec, const FHitResult& HitResult, float Damage, float StrainScale);

private:
	static bool ApplySpec(const FGameplayEffectSpecHandle& Spec, UShatterBreakableComponent* Breakable, const FHitResult& HitResult);
};
