#include "ShatterCueNotify_Burst.h"
#include "ShatterEffectLibrary.h"
#include "GameFramework/Actor.h"

bool UShatterCueNotify_Burst::OnExecute_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) const
{
	const FGameplayCueNotify_BurstEffects* Found = nullptr;

	// Wood.Something uses Wood if it has no own one
	for (FGameplayTag tag = UShatterEffectLibrary::GetCueMaterial(Parameters); tag.IsValid() && !Found; tag = tag.RequestDirectParent())
	{
		Found = MaterialEffects.Find(tag);
	}

	if (!Found) return Super::OnExecute_Implementation(Target, Parameters);

	// rest is the same as in the parent class
	UWorld* World = Target ? Target->GetWorld() : GetWorld();
	FGameplayCueNotify_SpawnContext SpawnContext(World, Target, Parameters);
	SpawnContext.SetDefaultSpawnCondition(&DefaultSpawnCondition);
	SpawnContext.SetDefaultPlacementInfo(&DefaultPlacementInfo);

	if (!DefaultSpawnCondition.ShouldSpawn(SpawnContext)) return false;

	FGameplayCueNotify_SpawnResult SpawnResult;
	Found->ExecuteEffects(SpawnContext, SpawnResult);
	OnBurst(Target, Parameters, SpawnResult);
	return false;
}

#if WITH_EDITOR
EDataValidationResult UShatterCueNotify_Burst::IsDataValid(FDataValidationContext& Context) const
{
	for (const auto& Material : MaterialEffects)
	{
		Material.Value.ValidateAssociatedAssets(this, Material.Key.ToString(), Context);
	}
	return Super::IsDataValid(Context);
}
#endif
