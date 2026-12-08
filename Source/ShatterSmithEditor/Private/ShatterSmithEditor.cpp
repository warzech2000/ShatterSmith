#include "ShatterSmithEditor.h"

#include "Menus/ShatterAssetActions.h"
#include "ToolMenus.h"

DEFINE_LOG_CATEGORY(LogShatterEditor);

void FShatterSmithEditorModule::StartupModule()
{
	UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FShatterSmithEditorModule::RegisterMenus));
}

void FShatterSmithEditorModule::ShutdownModule()
{
	UToolMenus::UnRegisterStartupCallback(this);
	UToolMenus::UnregisterOwner(this);
}

void FShatterSmithEditorModule::RegisterMenus()
{
	FToolMenuOwnerScoped OwnerScoped(this);
	FShatterAssetActions::Register();
}

IMPLEMENT_MODULE(FShatterSmithEditorModule, ShatterSmithEditor)
