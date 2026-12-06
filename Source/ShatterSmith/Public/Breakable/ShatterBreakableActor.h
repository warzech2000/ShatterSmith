#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShatterBreakableActor.generated.h"

class UStaticMeshComponent;
class UShatterBreakableComponent;

UCLASS(Blueprintable)
class SHATTERSMITH_API AShatterBreakableActor : public AActor
{
	GENERATED_BODY()

public:
	AShatterBreakableActor();

	UFUNCTION(BlueprintPure, Category = "ShatterSmith")
	UStaticMeshComponent* GetMeshComponent() const { return MeshComponent; }

	UFUNCTION(BlueprintPure, Category = "ShatterSmith")
	UShatterBreakableComponent* GetBreakableComponent() const { return BreakableComponent; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ShatterSmith")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ShatterSmith")
	TObjectPtr<UShatterBreakableComponent> BreakableComponent;
};
