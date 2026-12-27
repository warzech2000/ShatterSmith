#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "ShatterTypes.h"
#include "ShatterAttributeSet.generated.h"

class UAbilitySystemComponent;
class UShatterBreakableComponent;
struct FActiveGameplayEffectHandle;
struct FGameplayEffectSpec;

// what a gameplay effect can change on a breakable
UCLASS()
class SHATTERSMITHEFFECTS_API UShatterAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UShatterAttributeSet();

	// taking it away is damage
	UPROPERTY(BlueprintReadOnly, Category = "ShatterSmith")
	FGameplayAttributeData Integrity;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UShatterAttributeSet, Integrity)

	// only for the current hit, starts at 1 and multiplies the strain from the effect data
	UPROPERTY(BlueprintReadOnly, Category = "ShatterSmith")
	FGameplayAttributeData StrainScale;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UShatterAttributeSet, StrainScale)

	//todo start the status at the threshold and decay over time, effects can only fill these for now
	UPROPERTY(BlueprintReadOnly, Category = "ShatterSmith")
	FGameplayAttributeData Heat;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UShatterAttributeSet, Heat)

	UPROPERTY(BlueprintReadOnly, Category = "ShatterSmith")
	FGameplayAttributeData Frost;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UShatterAttributeSet, Frost)

	UPROPERTY(BlueprintReadOnly, Category = "ShatterSmith")
	FGameplayAttributeData Charge;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UShatterAttributeSet, Charge)

	UPROPERTY(BlueprintReadOnly, Category = "ShatterSmith")
	FGameplayAttributeData Corrosion;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UShatterAttributeSet, Corrosion)

	// links the attributes with a breakable, they follow each other after that
	void Setup(UShatterBreakableComponent* InBreakable, UAbilitySystemComponent* ASC);

	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;

	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;

	virtual bool PreGameplayEffectExecute(struct FGameplayEffectModCallbackData& Data) override;

	virtual void PostGameplayEffectExecute(const struct FGameplayEffectModCallbackData& Data) override;

private:
	UFUNCTION()
	void HandleDamaged(const FShatterHit& Hit, float IntegrityLeft);

	UFUNCTION()
	void HandleBroken(const FShatterHit& Hit);

	void HandleEffectApplied(UAbilitySystemComponent* Source, const FGameplayEffectSpec& Spec, FActiveGameplayEffectHandle Handle);

	void SyncIntegrity();

	TWeakObjectPtr<UShatterBreakableComponent> Breakable;

	float OldIntegrity = 0.f;

	// from all modifiers of one effect
	float PendingDamage = 0.f;
};
