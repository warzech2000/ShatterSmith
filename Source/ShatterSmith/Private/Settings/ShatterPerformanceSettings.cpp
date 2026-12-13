#include "Settings/ShatterPerformanceSettings.h"
#include "Settings/ShatterSettings.h"
#include "ShatterTags.h"
#include "HAL/IConsoleManager.h"
#include "Scalability.h"

static TAutoConsoleVariable<int32> CVarShatterQuality(
	TEXT("ShatterSmith.Quality"),
	-1,
	TEXT("ShatterSmith quality. -1 = auto (scalability or project default), 0 = Low, 1 = Medium, 2 = High, 3 = Epic"));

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

const FShatterGroupSettings& UShatterPerformanceSettings::GetGroupOrDefault(const FGameplayTag& GroupTag) const
{
	if (auto Group = Groups.Find(GroupTag)) return *Group;

	// unknown or empty tag, use the default group
	if (auto Group = Groups.Find(UShatterSettings::Get()->DefaultGroup)) return *Group;

	static const FShatterGroupSettings Fallback;
	return Fallback;
}

const FShatterQualityPreset& UShatterPerformanceSettings::GetActivePreset() const
{
	return GetQualityPreset(GetActiveQuality());
}

EShatterQuality UShatterPerformanceSettings::GetActiveQuality()
{
	int32 forced = CVarShatterQuality.GetValueOnGameThread();
	if (forced >= 0)
	{
		return (EShatterQuality)FMath::Min(forced, (int32)EShatterQuality::Epic);
	}

	auto Settings = Get();
	if (!Settings->bFollowScalability) return Settings->DefaultQuality;

	// effects quality goes 0-4, cinematic counts as epic
	int32 level = Scalability::GetQualityLevels().EffectsQuality;
	if (level < 0) return Settings->DefaultQuality;
	return (EShatterQuality)FMath::Clamp(level, 0, (int32)EShatterQuality::Epic);
}

// set as console, by code gets ignored once someone typed the cvar
void UShatterPerformanceSettings::SetQualityOverride(EShatterQuality Quality)
{
	CVarShatterQuality->Set((int32)Quality, ECVF_SetByConsole);
}

void UShatterPerformanceSettings::ClearQualityOverride()
{
	CVarShatterQuality->Set(-1, ECVF_SetByConsole);
}
