#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "ShatterAttributeSet.generated.h"

// what a gameplay effect can change on a breakable
//todo heat, frost, charge and corrosion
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
};
