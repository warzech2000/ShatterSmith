#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "GameplayTagContainer.h"
#include "ShatterEffectsSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Effects"))
class SHATTERSMITHEFFECTS_API UShatterEffectsSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UShatterEffectsSettings();

	virtual FName GetCategoryName() const override;

	static const UShatterEffectsSettings* Get();

	UPROPERTY(Config, EditAnywhere, Category = "Status", meta = (ClampMin = "1"))
	float StatusThreshold = 100.f;

	UPROPERTY(Config, EditAnywhere, Category = "Status", meta = (ClampMin = "0"))
	float StatusDecayPerSecond = 10.f;

	UPROPERTY(Config, EditAnywhere, Category = "Chain", meta = (ClampMin = "0", Units = "cm"))
	float ChainRadius = 600.f;

	UPROPERTY(Config, EditAnywhere, Category = "Chain", meta = (ClampMin = "0"))
	int32 MaxChainTargets = 3;

	UPROPERTY(Config, EditAnywhere, Category = "Cues", meta = (Categories = "GameplayCue"))
	FGameplayTag CueRoot;
};
