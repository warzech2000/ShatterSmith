#include "ShatterGameplayEffectComponent.h"
#include "ShatterEffectData.h"
#include "GameplayEffect.h"
#include "Misc/DataValidation.h"

#define LOCTEXT_NAMESPACE "ShatterGameplayEffectComponent"

UShatterGameplayEffectComponent::UShatterGameplayEffectComponent()
{
#if WITH_EDITORONLY_DATA
	EditorFriendlyName = TEXT("Shatter Effect");
#endif
}

const UShatterEffectData* UShatterGameplayEffectComponent::FindData(const UGameplayEffect* GameplayEffect)
{
	if (!GameplayEffect) return nullptr;

	auto Found = GameplayEffect->FindComponent<UShatterGameplayEffectComponent>();
	return Found ? Found->EffectData : nullptr;
}

#if WITH_EDITOR
EDataValidationResult UShatterGameplayEffectComponent::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (!EffectData)
	{
		Context.AddError(LOCTEXT("NoData", "Shatter Effect has no effect data"));
		Result = EDataValidationResult::Invalid;
	}

	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
