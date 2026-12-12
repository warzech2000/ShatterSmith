#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "GameplayTagContainer.h"
#include "ShatterTypes.h"
#include "ShatterFractureSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Fracture"))
class SHATTERSMITH_API UShatterFractureSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UShatterFractureSettings();

	virtual FName GetCategoryName() const override;

	static const UShatterFractureSettings* Get();

	const FShatterMaterialClass* FindMaterialClass(const FGameplayTag& MaterialTag) const;

	const FShatterSizeClass* FindSizeClass(float Size) const;

	const FShatterUsageClass* FindUsageClass(FName UsageName) const;

	UPROPERTY(Config, EditAnywhere, Category = "Materials", meta = (Categories = "Shatter.Material"))
	FGameplayTag DefaultMaterialClass;

	UPROPERTY(Config, EditAnywhere, Category = "Materials", meta = (Categories = "Shatter.Material"))
	TMap<FGameplayTag, FShatterMaterialClass> MaterialClasses;

	UPROPERTY(Config, EditAnywhere, Category = "Sizes", meta = (TitleProperty = "Name"))
	TArray<FShatterSizeClass> SizeClasses;

	UPROPERTY(Config, EditAnywhere, Category = "Levels", meta = (ClampMin = "2", ClampMax = "16"))
	int32 PiecesPerSplit = 4;

	UPROPERTY(Config, EditAnywhere, Category = "Levels", meta = (ClampMin = "1", Units = "cm"))
	float MinSplitSize = 15.f;

	// only for meshes with no simple collision or with complex as simple
	UPROPERTY(Config, EditAnywhere, Category = "Collision")
	bool bFixSourceCollision = true;

	UPROPERTY(Config, EditAnywhere, Category = "Collision", meta = (ClampMin = "1", ClampMax = "32", EditCondition = "bFixSourceCollision"))
	int32 SourceHullCount = 4;

	UPROPERTY(Config, EditAnywhere, Category = "Usage")
	FName DefaultUsage = TEXT("Background");

	UPROPERTY(Config, EditAnywhere, Category = "Usage", meta = (TitleProperty = "Name"))
	TArray<FShatterUsageClass> UsageClasses;
};
