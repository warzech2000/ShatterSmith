#include "Menus/ShatterFolderActions.h"

#include "ShatterSmithEditor.h"
#include "Menus/ShatterAssetActions.h"
#include "Pipeline/ShatterCollectionBuilder.h"
#include "Settings/ShatterSettings.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "ContentBrowserMenuContexts.h"
#include "Engine/StaticMesh.h"
#include "Misc/MessageDialog.h"
#include "ToolMenus.h"

#define LOCTEXT_NAMESPACE "ShatterFolderActions"

void FShatterFolderActions::Register()
{
	UToolMenu* Menu = UToolMenus::Get()->ExtendMenu("ContentBrowser.FolderContextMenu");
	if (!Menu) return;

	FToolMenuSection& Section = Menu->FindOrAddSection("ShatterSmith", LOCTEXT("SectionLabel", "ShatterSmith"));

	Section.AddMenuEntry(
		"ShatterSmith_MakeFolderBreakable",
		LOCTEXT("MakeFolderBreakableLabel", "Make Breakable"),
		LOCTEXT("MakeFolderBreakableTooltip", "Make breakables from all static meshes in this folder and its subfolders. Meshes that already have one are skipped."),
		FSlateIcon(),
		FToolMenuExecuteAction::CreateStatic(&FShatterFolderActions::ExecuteMakeBreakable));
}

void FShatterFolderActions::ExecuteMakeBreakable(const FToolMenuContext& MenuContext)
{
	const UContentBrowserFolderContext* Context = MenuContext.FindContext<UContentBrowserFolderContext>();
	if (!Context || Context->GetSelectedPackagePaths().Num() == 0) return;

	IAssetRegistry& AssetRegistry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get();
	if (AssetRegistry.IsLoadingAssets())
	{
		FMessageDialog::Open(EAppMsgType::Ok, LOCTEXT("StillLoading", "Assets are still being discovered, try again in a moment."));
		return;
	}

	TArray<UStaticMesh*> Meshes;
	int32 skipped = 0;
	FindMeshes(Context->GetSelectedPackagePaths(), Meshes, skipped);

	if (Meshes.Num() == 0)
	{
		FMessageDialog::Open(EAppMsgType::Ok, FText::Format(LOCTEXT("NothingToDo", "No static meshes to fracture here ({0} already have a breakable)."), skipped));
		return;
	}

	// whole folders can be a lot of meshes, ask first
	FText Question = FText::Format(LOCTEXT("Confirm", "Make breakables from {0} static mesh(es)?\n{1} already have one and will be skipped."), Meshes.Num(), skipped);
	if (FMessageDialog::Open(EAppMsgType::YesNo, Question) != EAppReturnType::Yes) return;

	FShatterAssetActions::MakeBreakable(Meshes);
}

void FShatterFolderActions::FindMeshes(const TArray<FString>& Folders, TArray<UStaticMesh*>& OutMeshes, int32& OutSkipped)
{
	IAssetRegistry& AssetRegistry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get();

	FARFilter Filter;
	Filter.ClassPaths.Add(UStaticMesh::StaticClass()->GetClassPathName());
	Filter.bRecursivePaths = true;
	for (const FString& Folder : Folders)
	{
		Filter.PackagePaths.Add(FName(*Folder));
	}

	TArray<FAssetData> Found;
	AssetRegistry.GetAssets(Filter, Found);

	//todo this loads every mesh just to check the name, could be slow on big folders
	for (const FAssetData& Asset : Found)
	{
		UStaticMesh* Mesh = Cast<UStaticMesh>(Asset.GetAsset());
		if (!Mesh) continue;

		if (HasBreakable(Mesh))
		{
			OutSkipped++;
			continue;
		}
		OutMeshes.Add(Mesh);
	}
}

bool FShatterFolderActions::HasBreakable(UStaticMesh* Mesh)
{
	IAssetRegistry& AssetRegistry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get();

	// same name the builder would give it, if it's there already it was made before
	FString Name = UShatterSettings::Get()->CollectionPrefix + FShatterCollectionBuilder::GetBaseName(Mesh);
	FString Package = FShatterCollectionBuilder::GetOutputFolder(Mesh) / Name;

	TArray<FAssetData> Existing;
	AssetRegistry.GetAssetsByPackageName(FName(*Package), Existing);
	return Existing.Num() > 0;
}

#undef LOCTEXT_NAMESPACE
