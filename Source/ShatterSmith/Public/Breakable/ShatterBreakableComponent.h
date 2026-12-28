#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "ShatterTypes.h"
#include "ShatterBreakableComponent.generated.h"

class AController;
class UDamageType;
class UGeometryCollection;
class UGeometryCollectionComponent;
class UStaticMeshComponent;
class UShatterBreakableComponent;
class UShatterBudgetSubsystem;
class UShatterFreezeSubsystem;
class UShatterPoolSubsystem;
struct FStreamableHandle;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnShatterDamagedSignature, const FShatterHit&, Hit, float, IntegrityLeft);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnShatterBrokenSignature, const FShatterHit&, Hit);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnShatterReadySignature, UShatterBreakableComponent*);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnShatterAnyHitSignature, UShatterBreakableComponent*, const FShatterHit&);

UCLASS(Blueprintable, ClassGroup = (ShatterSmith), meta = (BlueprintSpawnableComponent))
class SHATTERSMITH_API UShatterBreakableComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UShatterBreakableComponent();

	virtual void BeginPlay() override;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Breakable")
	TSoftObjectPtr<UGeometryCollection> GeometryCollection;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Breakable", meta = (Categories = "Shatter.Group"))
	FGameplayTag Group;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Breakable")
	bool bOverrideGroupSettings = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Breakable", meta = (EditCondition = "bOverrideGroupSettings"))
	FShatterGroupSettings GroupOverride;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Breakable", meta = (Categories = "Shatter.Material"))
	FGameplayTag MaterialClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Breakable", meta = (ClampMin = "1"))
	float MaxIntegrity = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Breakable")
	bool bListenToActorDamage = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Break Force", meta = (ClampMin = "0"))
	float BreakStrain = 500000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Break Force", meta = (ClampMin = "0"))
	float BreakImpulse = 300.f;

	UFUNCTION(BlueprintCallable, Category = "ShatterSmith")
	void ApplyHit(const FShatterHit& Hit);

	UFUNCTION(BlueprintCallable, Category = "ShatterSmith")
	void Break(const FShatterHit& Hit);

	// removes the broken pieces, budget calls it when there are too many
	UFUNCTION(BlueprintCallable, Category = "ShatterSmith")
	void RemoveDebris(bool bFadeOut = true);

	const FShatterGroupSettings& GetGroupSettings() const;

	// from the material class, 1 when there is nothing set for this effect
	UFUNCTION(BlueprintPure, Category = "ShatterSmith")
	float GetEffectMultiplier(FGameplayTag Effect) const;

	UFUNCTION(BlueprintPure, Category = "ShatterSmith")
	bool IsBroken() const { return bBroken; }

	UFUNCTION(BlueprintPure, Category = "ShatterSmith")
	float GetIntegrity() const { return Integrity; }

	UFUNCTION(BlueprintPure, Category = "ShatterSmith")
	UGeometryCollectionComponent* GetBrokenCollection() const { return BrokenCollection; }

	UPROPERTY(BlueprintAssignable)
	FOnShatterDamagedSignature OnDamaged;

	UPROPERTY(BlueprintAssignable)
	FOnShatterBrokenSignature OnBroken;

	// every breakable calls it on begin play, effects module adds the ability system there
	static FOnShatterReadySignature OnReady;

	// same as OnDamaged and OnBroken but for all breakables at once, so nothing has to be bound on each one
	static FOnShatterAnyHitSignature OnAnyDamaged;
	static FOnShatterAnyHitSignature OnAnyBroken;

private:
	UFUNCTION()
	void HandleTakeAnyDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);

	UStaticMeshComponent* FindSourceMesh() const;

	UGeometryCollectionComponent* SpawnCollection(UGeometryCollection* Collection, UStaticMeshComponent* SourceMesh, bool bSimulate);

	void RequestLoad();

	void HandleCollectionLoaded();

	void CheckPreloadDistance();

	void HandleBreakDelay();

	void ApplyBreakFields(FShatterHit Hit);

	void ApplyForce(const FShatterHit& Hit);

	void PushPieces(FShatterHit Hit, int32 TriesLeft);

	void Crumble(int32 LevelsLeft);

	UFUNCTION()
	void HandleFullyDecayed();

	void ApplySleepTimes();

	void CheckFreeze();

	void ReleaseFrozen();

	void DestroyDebris();

	UPROPERTY()
	TObjectPtr<UGeometryCollectionComponent> BrokenCollection;

	// preloaded mode only, hidden and not simulating until the break
	UPROPERTY()
	TObjectPtr<UGeometryCollectionComponent> PreloadedCollection;

	TSharedPtr<FStreamableHandle> LoadHandle;

	// property so a destroyed instigator gets cleared while we wait
	UPROPERTY()
	FShatterHit PendingHit;

	bool bBreakPending = false;

	// weak, EndPlay can come after the world is gone
	TWeakObjectPtr<UShatterBudgetSubsystem> Budget;

	TWeakObjectPtr<UShatterFreezeSubsystem> Freezer;

	// set when the broken collection came from the pool, it goes back there instead of being destroyed
	TWeakObjectPtr<UShatterPoolSubsystem> Pool;

	int32 FrozenDebris = INDEX_NONE;

	double BreakTime = 0.0;

	FTimerHandle SleepTimer;

	FTimerHandle RemoveTimer;

	FTimerHandle FreezeTimer;

	FTimerHandle StreamTimer;

	FTimerHandle DelayTimer;

	float Integrity = 0.f;

	bool bBroken = false;
};
