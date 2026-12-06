#include "ShatterEffectsSettings.h"
#include "ShatterEffectTags.h"

UShatterEffectsSettings::UShatterEffectsSettings()
{
	CueRoot = ShatterEffectTags::GameplayCue_Shatter;
}

FName UShatterEffectsSettings::GetCategoryName() const
{
	return TEXT("ShatterSmith");
}

const UShatterEffectsSettings* UShatterEffectsSettings::Get()
{
	return GetDefault<UShatterEffectsSettings>();
}
