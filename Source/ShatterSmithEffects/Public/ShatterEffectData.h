#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "ShatterTypes.h"
#include "ShatterEffectData.generated.h"

class AActor;

// what one effect does to a breakable, damage is not here because it comes from the gameplay effect
UCLASS(BlueprintType)
class SHATTERSMITHEFFECTS_API UShatterEffectData : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect", meta = (Categories = "Shatter.Effect"))
	FGameplayTag Effect;

	// 0 = the whole object
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect", meta = (ClampMin = "0", Units = "cm"))
	float Radius = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect", meta = (ShowOnlyInnerProperties))
	FShatterForce Force;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Status", meta = (Categories = "Shatter.Status"))
	FGameplayTag Status;

	// added on every hit, the status starts at the threshold from the settings
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Status", meta = (ClampMin = "0"))
	float StatusBuildup = 0.f;

	//todo piece cue
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cues", meta = (Categories = "GameplayCue"))
	FGameplayTag HitCue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cues", meta = (Categories = "GameplayCue"))
	FGameplayTag StatusCue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cues", meta = (Categories = "GameplayCue"))
	FGameplayTag BreakCue;

	// hit with the values from this asset, no damage in it yet
	UFUNCTION(BlueprintPure, Category = "ShatterSmith")
	FShatterHit MakeHit(FVector Location, FVector Direction, AActor* Instigator = nullptr) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
