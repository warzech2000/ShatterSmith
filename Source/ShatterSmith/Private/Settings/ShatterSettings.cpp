#include "Settings/ShatterSettings.h"
#include "ShatterTags.h"

UShatterSettings::UShatterSettings()
{
	DefaultGroup = ShatterTags::Group_Prop;
}

FName UShatterSettings::GetCategoryName() const
{
	return TEXT("ShatterSmith");
}

const UShatterSettings* UShatterSettings::Get()
{
	return GetDefault<UShatterSettings>();
}
