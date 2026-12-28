#include "ShatterEffectTags.h"

namespace ShatterEffectTags
{
	UE_DEFINE_GAMEPLAY_TAG(Status_Burning, "Shatter.Status.Burning");
	UE_DEFINE_GAMEPLAY_TAG(Status_Frozen, "Shatter.Status.Frozen");
	UE_DEFINE_GAMEPLAY_TAG(Status_Charged, "Shatter.Status.Charged");
	UE_DEFINE_GAMEPLAY_TAG(Status_Corroded, "Shatter.Status.Corroded");
	UE_DEFINE_GAMEPLAY_TAG(Status_Brittle, "Shatter.Status.Brittle");

	UE_DEFINE_GAMEPLAY_TAG(SetByCaller_Strain, "Shatter.SetByCaller.Strain");
	UE_DEFINE_GAMEPLAY_TAG(SetByCaller_Buildup, "Shatter.SetByCaller.Buildup");

	// one cue on a parent tag plays for everything under it that has no own cue
	UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Shatter, "GameplayCue.Shatter");
	UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Kinetic_Hit, "GameplayCue.Shatter.Kinetic.Hit");
	UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Kinetic_Break, "GameplayCue.Shatter.Kinetic.Break");
	UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Explosive_Hit, "GameplayCue.Shatter.Explosive.Hit");
	UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Explosive_Break, "GameplayCue.Shatter.Explosive.Break");
}
