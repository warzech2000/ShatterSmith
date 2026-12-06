#include "Settings/ShatterPerformanceSettings.h"
#include "ShatterTags.h"

namespace
{
	FShatterQualityPreset MakePreset(int32 MaxCollections, int32 MaxPieces, float LifetimeScale, int32 MaxLevel, bool bPieceEffects, float MinCollisionSize)
	{
		FShatterQualityPreset Preset;
		Preset.MaxActiveCollections = MaxCollections;
		Preset.MaxSimulatedPieces = MaxPieces;
		Preset.DebrisLifetimeScale = LifetimeScale;
		Preset.MaxFractureLevel = MaxLevel;
		Preset.bPerPieceEffects = bPieceEffects;
		Preset.MinCollisionPieceSize = MinCollisionSize;
		return Preset;
	}

	FShatterGroupSettings MakeGroup(EShatterSwapMode SwapMode, EShatterDebrisMode DebrisMode, float Lifetime, int32 MaxPieces, int32 Priority, float Crumble)
	{
		FShatterGroupSettings Group;
		Group.SwapMode = SwapMode;
		Group.DebrisMode = DebrisMode;
		Group.DebrisLifetime = Lifetime;
		Group.MaxPieces = MaxPieces;
		Group.BudgetPriority = Priority;
		Group.CrumbleAmount = Crumble;
		return Group;
	}
}

UShatterPerformanceSettings::UShatterPerformanceSettings()
{
	QualityPresets.Add(EShatterQuality::Low, MakePreset(6, 128, 0.4f, 1, false, 30.f));
	QualityPresets.Add(EShatterQuality::Medium, MakePreset(12, 320, 0.7f, 2, false, 15.f));
	QualityPresets.Add(EShatterQuality::High, MakePreset(24, 768, 1.f, 2, true, 8.f));
	QualityPresets.Add(EShatterQuality::Epic, MakePreset(48, 2048, 1.5f, 3, true, 4.f));

	Groups.Add(ShatterTags::Group_Enemy, MakeGroup(EShatterSwapMode::SpawnOnBreak, EShatterDebrisMode::Fade, 3.f, 24, 0, 0.3f));
	Groups.Add(ShatterTags::Group_Prop, MakeGroup(EShatterSwapMode::SpawnOnBreak, EShatterDebrisMode::Fade, 8.f, 48, 1, 0.6f));
	Groups.Add(ShatterTags::Group_Environment, MakeGroup(EShatterSwapMode::SpawnOnBreak, EShatterDebrisMode::RemoveOnSleep, 20.f, 128, 2, 0.8f));

	FShatterGroupSettings Hero = MakeGroup(EShatterSwapMode::Preloaded, EShatterDebrisMode::Keep, 0.f, 256, 3, 1.f);
	Hero.bUseAbilitySystem = true;
	Groups.Add(ShatterTags::Group_Hero, Hero);
}

FName UShatterPerformanceSettings::GetCategoryName() const
{
	return TEXT("ShatterSmith");
}

const UShatterPerformanceSettings* UShatterPerformanceSettings::Get()
{
	return GetDefault<UShatterPerformanceSettings>();
}

const FShatterQualityPreset& UShatterPerformanceSettings::GetQualityPreset(EShatterQuality Quality) const
{
	if (const FShatterQualityPreset* Preset = QualityPresets.Find(Quality))
	{
		return *Preset;
	}

	static const FShatterQualityPreset Fallback;
	return Fallback;
}

const FShatterGroupSettings* UShatterPerformanceSettings::FindGroup(const FGameplayTag& GroupTag) const
{
	return Groups.Find(GroupTag);
}
