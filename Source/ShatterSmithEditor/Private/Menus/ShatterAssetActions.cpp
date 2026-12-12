#include "Menus/ShatterAssetActions.h"

#include "ShatterSmithEditor.h"
#include "Pipeline/ShatterBlueprintBuilder.h"
#include "Pipeline/ShatterCollectionBuilder.h"
#include "Pipeline/ShatterCollision.h"
#include "Pipeline/ShatterFracturePlan.h"
#include "ContentBrowserMenuContexts.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "Engine/StaticMesh.h"
#include "Framework/Notifications/NotificationManager.h"
#include "GeometryCollection/GeometryCollectionObject.h"
#include "Misc/ScopedSlowTask.h"
#include "Settings/ShatterFractureSettings.h"
#include "ToolMenus.h"
#include "Widgets/Notifications/SNotificationList.h"

#define LOCTEXT_NAMESPACE "ShatterAssetActions"

void FShatterAssetActions::Register()
{
	UToolMenu* Menu = UE::ContentBrowser::ExtendToolMenu_AssetContextMenu(UStaticMesh::StaticClass());
	if (!Menu) return;

	FToolMenuSection& Section = Menu->FindOrAddSection("ShatterSmith", LOCTEXT("SectionLabel", "ShatterSmith"));

	FToolUIAction Action;
	Action.ExecuteAction = FToolMenuExecuteAction::CreateStatic(&FShatterAssetActions::ExecuteMakeBreakable);

	Section.AddMenuEntry(
		"ShatterSmith_MakeBreakable",
		LOCTEXT("MakeBreakableLabel", "Make Breakable"),
		LOCTEXT("MakeBreakableTooltip", "Fracture the selected meshes into geometry collections and create breakable Blueprints from them."),
		FSlateIcon(),
		Action);
}

void FShatterAssetActions::ExecuteMakeBreakable(const FToolMenuContext& MenuContext)
{
	const UContentBrowserAssetContextMenuContext* Context = UContentBrowserAssetContextMenuContext::FindContextWithAssets(MenuContext);
	if (!Context) return;

	MakeBreakable(Context->LoadSelectedObjects<UStaticMesh>());
}

void FShatterAssetActions::MakeBreakable(const TArray<UStaticMesh*>& Meshes)
{
	if (Meshes.Num() == 0) return;

	FScopedSlowTask SlowTask(Meshes.Num(), LOCTEXT("MakingBreakables", "Making breakables"));
	SlowTask.MakeDialog(true);

	TArray<UObject*> Created;
	int32 BuiltCount = 0;

	for (UStaticMesh* Mesh : Meshes)
	{
		if (SlowTask.ShouldCancel()) break;

		SlowTask.EnterProgressFrame(1.f, FText::Format(LOCTEXT("MakingBreakable", "Fracturing {0}"), FText::FromString(GetNameSafe(Mesh))));
		if (!Mesh) continue;

		const FShatterFracturePlan Plan = FShatterFracturePlan::Make(Mesh);
		UE_LOG(LogShatterEditor, Log, TEXT("%s: %s"), *Mesh->GetName(), *Plan.ToString());

		// intact prop uses the collision of the source mesh
		auto FractureSettings = UShatterFractureSettings::Get();
		if (FractureSettings->bFixSourceCollision)
		{
			FShatterCollision::FixSourceMesh(Mesh, FractureSettings->SourceHullCount);
		}

		UGeometryCollection* Collection = FShatterCollectionBuilder::CreateFromStaticMesh(Mesh, Plan.Params);
		if (!Collection)
		{
			UE_LOG(LogShatterEditor, Warning, TEXT("Couldn't create geometry collection for %s"), *Mesh->GetName());
			continue;
		}

		UE_LOG(LogShatterEditor, Log, TEXT("%s: %d pieces"), *Collection->GetName(), FShatterCollectionBuilder::CountPieces(Collection));
		Created.Add(Collection);

		if (UBlueprint* Blueprint = FShatterBlueprintBuilder::CreateBreakableBlueprint(Mesh, Collection, Plan))
		{
			Created.Add(Blueprint);
			++BuiltCount;
		}
	}

	if (Created.Num() > 0 && GEditor)
	{
		GEditor->SyncBrowserToObjects(Created);
	}

	FNotificationInfo Info(FText::Format(LOCTEXT("MadeBreakables", "Created {0} breakable(s)"), BuiltCount));
	Info.ExpireDuration = 4.f;
	FSlateNotificationManager::Get().AddNotification(Info);
}

#undef LOCTEXT_NAMESPACE
