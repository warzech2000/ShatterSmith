#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "ShatterTypes.generated.h"

class AActor;
class UPhysicalMaterial;

UENUM(BlueprintType)
enum class EShatterQuality : uint8
{
	Low,
	Medium,
	High,
	Epic
};

UENUM(BlueprintType)
enum class EShatterSwapMode : uint8
{
	SpawnOnBreak,
	Preloaded,
	Pooled,
	RootProxy
};

UENUM(BlueprintType)
enum class EShatterDebrisMode : uint8
{
	Keep,
	Fade,
	RemoveOnSleep,
	FreezeToInstances
};

UENUM(BlueprintType)
enum class EShatterFractureMethod : uint8
{
	Voronoi,
	ClusteredVoronoi,
	Planar,
	Radial,
	Brick
};

UENUM(BlueprintType)
enum class EShatterFalloff : uint8
{
	None,
	Linear,
	Squared
};

//todo random and inward, electric and implosion will need them
UENUM(BlueprintType)
enum class EShatterPushMode : uint8
{
	Outward,
	HitDirection
};

// how hard the break is, defaults are the same as a plain break
USTRUCT(BlueprintType)
struct SHATTERSMITH_API FShatterForce
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Force", meta = (ClampMin = "0"))
	float Strain = 500000.f;

	// from the hit point to the hit radius, for strain and push
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Force")
	EShatterFalloff Falloff = EShatterFalloff::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Force")
	EShatterPushMode PushMode = EShatterPushMode::Outward;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Force", meta = (ClampMin = "0", Units = "cm/s"))
	float PieceVelocity = 300.f;

	// gets divided by the mass of the whole object, so heavy things move less
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Force", meta = (ClampMin = "0"))
	float Impulse = 0.f;

	// chance to fall apart into the smallest pieces
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Force", meta = (ClampMin = "0", ClampMax = "1"))
	float CrumbleChance = 0.f;

	// time between the last hit and the break
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Force", meta = (ClampMin = "0", Units = "s"))
	float Delay = 0.f;
};

USTRUCT(BlueprintType)
struct SHATTERSMITH_API FShatterHit
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
	FVector Direction = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit", meta = (ClampMin = "0"))
	float Damage = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit", meta = (ClampMin = "0", Units = "cm"))
	float Radius = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit", meta = (Categories = "Shatter.Effect"))
	FGameplayTag Effect;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
	TObjectPtr<AActor> Instigator = nullptr;

	// off = the breakable uses its own break strain and impulse
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
	bool bUseForce = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit", meta = (EditCondition = "bUseForce"))
	FShatterForce Force;

	// sound and vfx for this hit, only the effects module plays them. Empty = nothing
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit", meta = (Categories = "GameplayCue"))
	FGameplayTag HitCue;

	// only used when this is the hit that breaks it
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit", meta = (Categories = "GameplayCue"))
	FGameplayTag BreakCue;
};

USTRUCT(BlueprintType)
struct SHATTERSMITH_API FShatterQualityPreset
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality", meta = (ClampMin = "1"))
	int32 MaxActiveCollections = 16;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality", meta = (ClampMin = "1"))
	int32 MaxSimulatedPieces = 512;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality", meta = (ClampMin = "0.1"))
	float DebrisLifetimeScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality", meta = (ClampMin = "1"))
	int32 MaxFractureLevel = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality")
	bool bPerPieceEffects = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality", meta = (ClampMin = "0", Units = "cm"))
	float MinCollisionPieceSize = 10.f;
};

USTRUCT(BlueprintType)
struct SHATTERSMITH_API FShatterGroupSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Group")
	EShatterSwapMode SwapMode = EShatterSwapMode::SpawnOnBreak;

	// hidden collections kept ready per asset
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Group", meta = (ClampMin = "1", EditCondition = "SwapMode == EShatterSwapMode::Pooled"))
	int32 PoolSize = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Group")
	EShatterDebrisMode DebrisMode = EShatterDebrisMode::Fade;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Group", meta = (ClampMin = "0", Units = "s", EditCondition = "DebrisMode != EShatterDebrisMode::Keep"))
	float DebrisLifetime = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Group", meta = (ClampMin = "1"))
	int32 MaxPieces = 64;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Group")
	int32 BudgetPriority = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Group", meta = (ClampMin = "0", ClampMax = "1"))
	float CrumbleAmount = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Collision", meta = (InlineEditConditionToggle))
	bool bOverrideMinCollisionSize = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Collision", meta = (ClampMin = "0", Units = "cm", EditCondition = "bOverrideMinCollisionSize"))
	float MinCollisionPieceSize = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
	bool bUseAbilitySystem = false;
};

USTRUCT(BlueprintType)
struct SHATTERSMITH_API FShatterMaterialClass
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Material")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fracture")
	EShatterFractureMethod FractureMethod = EShatterFractureMethod::Voronoi;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fracture", meta = (ClampMin = "2"))
	int32 BasePieceCount = 12;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fracture", meta = (ClampMin = "0.01"))
	float StrengthMultiplier = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (Categories = "Shatter.Effect"))
	TMap<FGameplayTag, float> EffectMultipliers;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection")
	TArray<TSoftObjectPtr<UPhysicalMaterial>> PhysicalMaterials;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection")
	TArray<FString> NameKeywords;
};

USTRUCT(BlueprintType)
struct SHATTERSMITH_API FShatterSizeClass
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Size")
	FName Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Size", meta = (ClampMin = "1", Units = "cm"))
	float MaxSize = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Size", meta = (ClampMin = "0.1"))
	float PieceCountScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Size", meta = (ClampMin = "1"))
	int32 FractureLevels = 1;
};

USTRUCT(BlueprintType)
struct SHATTERSMITH_API FShatterUsageClass
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Usage")
	FName Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Usage", meta = (ClampMin = "0.1"))
	float PieceCountScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Usage", meta = (ClampMin = "1"))
	int32 StrengthStages = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Usage")
	bool bAllowPartialBreak = false;
};
