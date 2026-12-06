#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Engine/EngineTypes.h"
#include "GameplayTagContainer.h"
#include "ShatterSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "General"))
class SHATTERSMITH_API UShatterSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UShatterSettings();

	virtual FName GetCategoryName() const override;

	static const UShatterSettings* Get();

	UPROPERTY(Config, EditAnywhere, Category = "Defaults", meta = (Categories = "Shatter.Group"))
	FGameplayTag DefaultGroup;

	UPROPERTY(Config, EditAnywhere, Category = "Generated Assets")
	bool bPlaceNextToSource = true;

	UPROPERTY(Config, EditAnywhere, Category = "Generated Assets")
	FString OutputFolderName = TEXT("Breakables");

	UPROPERTY(Config, EditAnywhere, Category = "Generated Assets", meta = (EditCondition = "!bPlaceNextToSource", ContentDir))
	FDirectoryPath OutputRoot;

	UPROPERTY(Config, EditAnywhere, Category = "Generated Assets")
	FString CollectionPrefix = TEXT("GC_");

	UPROPERTY(Config, EditAnywhere, Category = "Generated Assets")
	FString BlueprintPrefix = TEXT("BP_");

	UPROPERTY(Config, EditAnywhere, Category = "Generated Assets")
	FString BlueprintSuffix = TEXT("_Breakable");
};
