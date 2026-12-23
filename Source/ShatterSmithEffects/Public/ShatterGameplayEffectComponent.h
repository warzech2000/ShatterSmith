#pragma once

#include "CoreMinimal.h"
#include "GameplayEffectComponent.h"
#include "ShatterGameplayEffectComponent.generated.h"

class UGameplayEffect;
class UShatterEffectData;

// add this to a gameplay effect to make it work on breakables
UCLASS(DisplayName = "Shatter Effect")
class SHATTERSMITHEFFECTS_API UShatterGameplayEffectComponent : public UGameplayEffectComponent
{
	GENERATED_BODY()

public:
	UShatterGameplayEffectComponent();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ShatterSmith")
	TObjectPtr<UShatterEffectData> EffectData;

	// null when the effect has nothing to do with breakables
	static const UShatterEffectData* FindData(const UGameplayEffect* GameplayEffect);

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
