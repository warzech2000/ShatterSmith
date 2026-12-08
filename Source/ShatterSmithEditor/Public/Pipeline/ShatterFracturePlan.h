#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Pipeline/ShatterCollectionBuilder.h"

class UStaticMesh;

struct SHATTERSMITHEDITOR_API FShatterFracturePlan
{
	FGameplayTag MaterialClass;
	FName SizeClass;
	FName UsageClass;
	float MeshSize = 0.f;
	float StrengthMultiplier = 1.f;
	FShatterFractureParams Params;

	static FShatterFracturePlan Make(const UStaticMesh* Mesh, FName Usage = NAME_None);

	static FGameplayTag DetectMaterialClass(const UStaticMesh* Mesh);

	static float GetMeshSize(const UStaticMesh* Mesh);

	FString ToString() const;
};
