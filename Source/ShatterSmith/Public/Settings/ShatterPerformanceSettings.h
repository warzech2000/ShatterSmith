#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "GameplayTagContainer.h"
#include "ShatterTypes.h"
#include "ShatterPerformanceSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Performance"))
class SHATTERSMITH_API UShatterPerformanceSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UShatterPerformanceSettings();

	virtual FName GetCategoryName() const override;

	static const UShatterPerformanceSettings* Get();

	const FShatterQualityPreset& GetQualityPreset(EShatterQuality Quality) const;

	const FShatterGroupSettings* FindGroup(const FGameplayTag& GroupTag) const;

	const FShatterGroupSettings& GetGroupOrDefault(const FGameplayTag& GroupTag) const;

	const FShatterQualityPreset& GetActivePreset() const;

	UFUNCTION(BlueprintPure, Category = "ShatterSmith")
	static EShatterQuality GetActiveQuality();

	// for game settings menus, same as setting ShatterSmith.Quality
	UFUNCTION(BlueprintCallable, Category = "ShatterSmith")
	static void SetQualityOverride(EShatterQuality Quality);

	UFUNCTION(BlueprintCallable, Category = "ShatterSmith")
	static void ClearQualityOverride();

	UPROPERTY(Config, EditAnywhere, Category = "Quality")
	EShatterQuality DefaultQuality = EShatterQuality::High;

	UPROPERTY(Config, EditAnywhere, Category = "Quality")
	bool bFollowScalability = true;

	UPROPERTY(Config, EditAnywhere, Category = "Quality")
	TMap<EShatterQuality, FShatterQualityPreset> QualityPresets;

	UPROPERTY(Config, EditAnywhere, Category = "Groups", meta = (Categories = "Shatter.Group"))
	TMap<FGameplayTag, FShatterGroupSettings> Groups;

	UPROPERTY(Config, EditAnywhere, Category = "Streaming", meta = (ClampMin = "0", Units = "cm"))
	float PreloadDistance = 3000.f;
};
