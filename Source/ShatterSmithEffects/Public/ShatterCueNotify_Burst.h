#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Burst.h"
#include "ShatterCueNotify_Burst.generated.h"

// one shot cue for hits and breaks, can have different sound and vfx for every material class
UCLASS(meta = (DisplayName = "Shatter Burst Cue"))
class SHATTERSMITHEFFECTS_API UShatterCueNotify_Burst : public UGameplayCueNotify_Burst
{
	GENERATED_BODY()

protected:
	// played instead of Burst Effects when the breakable is made of this
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GCN Effects", meta = (Categories = "Shatter.Material"))
	TMap<FGameplayTag, FGameplayCueNotify_BurstEffects> MaterialEffects;

	virtual bool OnExecute_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) const override;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
