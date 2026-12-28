#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "ShatterEffectData.h"
#include "ShatterGameplayEffects.generated.h"

// ready to use effects, make a child blueprint to change the damage or to use your own data asset

UCLASS()
class SHATTERSMITHEFFECTS_API UShatterKineticData : public UShatterEffectData
{
	GENERATED_BODY()

public:
	UShatterKineticData();
};

UCLASS()
class SHATTERSMITHEFFECTS_API UShatterExplosiveData : public UShatterEffectData
{
	GENERATED_BODY()

public:
	UShatterExplosiveData();
};

// one hit, use it with ApplyEffectToBreakable
UCLASS()
class SHATTERSMITHEFFECTS_API UShatterKineticEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UShatterKineticEffect();
};

// use it with ApplyEffectInRadius, on a single breakable it works like a direct hit
UCLASS()
class SHATTERSMITHEFFECTS_API UShatterExplosiveEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UShatterExplosiveEffect();
};
