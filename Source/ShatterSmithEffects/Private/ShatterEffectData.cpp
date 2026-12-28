#include "ShatterEffectData.h"
#include "GameFramework/Actor.h"
#include "Misc/DataValidation.h"

#define LOCTEXT_NAMESPACE "ShatterEffectData"

FShatterHit UShatterEffectData::MakeHit(FVector Location, FVector Direction, AActor* Instigator) const
{
	FShatterHit Hit;
	Hit.Location = Location;
	Hit.Direction = Direction.GetSafeNormal();
	Hit.Radius = Radius;
	Hit.Effect = Effect;
	Hit.Instigator = Instigator;
	Hit.bUseForce = true;
	Hit.Force = Force;
	Hit.HitCue = HitCue;
	Hit.BreakCue = BreakCue;
	return Hit;
}

#if WITH_EDITOR
EDataValidationResult UShatterEffectData::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	// without it the material class can't scale anything
	if (!Effect.IsValid())
	{
		Context.AddError(LOCTEXT("NoEffect", "Effect tag is not set"));
		Result = EDataValidationResult::Invalid;
	}

	if (StatusBuildup > 0.f && !Status.IsValid())
	{
		Context.AddError(LOCTEXT("NoStatus", "Status buildup is set but there is no status tag"));
		Result = EDataValidationResult::Invalid;
	}

	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
