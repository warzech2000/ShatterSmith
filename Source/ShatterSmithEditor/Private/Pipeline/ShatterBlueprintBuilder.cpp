#include "Pipeline/ShatterBlueprintBuilder.h"

#include "Pipeline/ShatterCollectionBuilder.h"
#include "Pipeline/ShatterFracturePlan.h"
#include "Settings/ShatterSettings.h"
#include "Breakable/ShatterBreakableActor.h"
#include "Breakable/ShatterBreakableComponent.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/StaticMesh.h"
#include "GeometryCollection/GeometryCollectionObject.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "UObject/Package.h"

UBlueprint* FShatterBlueprintBuilder::CreateBreakableBlueprint(UStaticMesh* Mesh, UGeometryCollection* Collection, const FShatterFracturePlan& Plan)
{
	if (!Mesh) return nullptr;

	const UShatterSettings* Settings = UShatterSettings::Get();
	const FString Folder = FShatterCollectionBuilder::GetOutputFolder(Mesh);
	const FString AssetName = Settings->BlueprintPrefix + FShatterCollectionBuilder::GetBaseName(Mesh) + Settings->BlueprintSuffix;

	FAssetToolsModule& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools");

	FString PackageName;
	FString UniqueName;
	AssetTools.Get().CreateUniqueAssetName(Folder / AssetName, TEXT(""), PackageName, UniqueName);

	UPackage* Package = CreatePackage(*PackageName);
	if (!Package) return nullptr;

	UBlueprint* Blueprint = FKismetEditorUtilities::CreateBlueprint(AShatterBreakableActor::StaticClass(), Package, FName(*UniqueName), BPTYPE_Normal);
	if (!Blueprint) return nullptr;

	ApplyDefaults(Blueprint, Mesh, Collection, Plan);

	FAssetRegistryModule::AssetCreated(Blueprint);
	Blueprint->MarkPackageDirty();

	return Blueprint;
}

void FShatterBlueprintBuilder::ApplyDefaults(UBlueprint* Blueprint, UStaticMesh* Mesh, UGeometryCollection* Collection, const FShatterFracturePlan& Plan)
{
	if (!Blueprint || !Blueprint->GeneratedClass) return;

	AShatterBreakableActor* Defaults = Cast<AShatterBreakableActor>(Blueprint->GeneratedClass->GetDefaultObject());
	if (!Defaults) return;

	Defaults->Modify();

	if (UStaticMeshComponent* MeshComponent = Defaults->GetMeshComponent())
	{
		MeshComponent->Modify();
		MeshComponent->SetStaticMesh(Mesh);
	}

	if (UShatterBreakableComponent* Breakable = Defaults->GetBreakableComponent())
	{
		Breakable->Modify();
		Breakable->GeometryCollection = Collection;
		Breakable->MaterialClass = Plan.MaterialClass;
		Breakable->MaxIntegrity *= Plan.StrengthMultiplier;
	}
}
