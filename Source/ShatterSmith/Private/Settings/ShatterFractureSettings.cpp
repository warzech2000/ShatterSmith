#include "Settings/ShatterFractureSettings.h"
#include "ShatterTags.h"

#define LOCTEXT_NAMESPACE "ShatterFractureSettings"

namespace
{
	FShatterMaterialClass MakeMaterial(const FText& Name, EShatterFractureMethod Method, int32 Pieces, float Strength, const TArray<FString>& Keywords)
	{
		FShatterMaterialClass Material;
		Material.DisplayName = Name;
		Material.FractureMethod = Method;
		Material.BasePieceCount = Pieces;
		Material.StrengthMultiplier = Strength;
		Material.NameKeywords = Keywords;
		return Material;
	}

	FShatterSizeClass MakeSize(FName Name, float MaxSize, float PieceScale, int32 Levels)
	{
		FShatterSizeClass Size;
		Size.Name = Name;
		Size.MaxSize = MaxSize;
		Size.PieceCountScale = PieceScale;
		Size.FractureLevels = Levels;
		return Size;
	}

	FShatterUsageClass MakeUsage(FName Name, float PieceScale, int32 Stages, bool bPartial)
	{
		FShatterUsageClass Usage;
		Usage.Name = Name;
		Usage.PieceCountScale = PieceScale;
		Usage.StrengthStages = Stages;
		Usage.bAllowPartialBreak = bPartial;
		return Usage;
	}
}

UShatterFractureSettings::UShatterFractureSettings()
{
	DefaultMaterialClass = ShatterTags::Material_Stone;

	FShatterMaterialClass Wood = MakeMaterial(LOCTEXT("Wood", "Wood"), EShatterFractureMethod::Planar, 10, 0.8f, { TEXT("wood"), TEXT("plank"), TEXT("timber"), TEXT("crate") });
	Wood.EffectMultipliers.Add(ShatterTags::Effect_Fire, 1.5f);
	Wood.EffectMultipliers.Add(ShatterTags::Effect_Slice, 1.3f);
	Wood.EffectMultipliers.Add(ShatterTags::Effect_Acid, 0.8f);
	MaterialClasses.Add(ShatterTags::Material_Wood, Wood);

	FShatterMaterialClass Stone = MakeMaterial(LOCTEXT("Stone", "Stone"), EShatterFractureMethod::ClusteredVoronoi, 16, 1.5f, { TEXT("stone"), TEXT("rock"), TEXT("brick"), TEXT("marble") });
	Stone.EffectMultipliers.Add(ShatterTags::Effect_Kinetic, 0.8f);
	Stone.EffectMultipliers.Add(ShatterTags::Effect_Explosive, 1.2f);
	Stone.EffectMultipliers.Add(ShatterTags::Effect_Fire, 0.3f);
	Stone.EffectMultipliers.Add(ShatterTags::Effect_Slice, 0.4f);
	MaterialClasses.Add(ShatterTags::Material_Stone, Stone);

	FShatterMaterialClass Concrete = MakeMaterial(LOCTEXT("Concrete", "Concrete"), EShatterFractureMethod::ClusteredVoronoi, 20, 2.f, { TEXT("concrete"), TEXT("cement") });
	Concrete.EffectMultipliers.Add(ShatterTags::Effect_Explosive, 1.3f);
	Concrete.EffectMultipliers.Add(ShatterTags::Effect_Fire, 0.4f);
	Concrete.EffectMultipliers.Add(ShatterTags::Effect_Slice, 0.3f);
	Concrete.EffectMultipliers.Add(ShatterTags::Effect_Acid, 1.3f);
	MaterialClasses.Add(ShatterTags::Material_Concrete, Concrete);

	FShatterMaterialClass Glass = MakeMaterial(LOCTEXT("Glass", "Glass"), EShatterFractureMethod::Radial, 24, 0.3f, { TEXT("glass"), TEXT("window") });
	Glass.EffectMultipliers.Add(ShatterTags::Effect_Kinetic, 1.5f);
	Glass.EffectMultipliers.Add(ShatterTags::Effect_Ice, 1.2f);
	Glass.EffectMultipliers.Add(ShatterTags::Effect_Electric, 0.5f);
	MaterialClasses.Add(ShatterTags::Material_Glass, Glass);

	FShatterMaterialClass Metal = MakeMaterial(LOCTEXT("Metal", "Metal"), EShatterFractureMethod::Planar, 6, 3.f, { TEXT("metal"), TEXT("steel"), TEXT("iron") });
	Metal.EffectMultipliers.Add(ShatterTags::Effect_Kinetic, 0.5f);
	Metal.EffectMultipliers.Add(ShatterTags::Effect_Electric, 1.5f);
	Metal.EffectMultipliers.Add(ShatterTags::Effect_Acid, 1.6f);
	Metal.EffectMultipliers.Add(ShatterTags::Effect_Slice, 0.6f);
	MaterialClasses.Add(ShatterTags::Material_Metal, Metal);

	FShatterMaterialClass Ice = MakeMaterial(LOCTEXT("Ice", "Ice"), EShatterFractureMethod::Voronoi, 20, 0.6f, { TEXT("ice"), TEXT("frozen") });
	Ice.EffectMultipliers.Add(ShatterTags::Effect_Fire, 2.f);
	Ice.EffectMultipliers.Add(ShatterTags::Effect_Ice, 0.2f);
	Ice.EffectMultipliers.Add(ShatterTags::Effect_Kinetic, 1.3f);
	MaterialClasses.Add(ShatterTags::Material_Ice, Ice);

	FShatterMaterialClass Ceramic = MakeMaterial(LOCTEXT("Ceramic", "Ceramic"), EShatterFractureMethod::Voronoi, 14, 0.4f, { TEXT("ceramic"), TEXT("pottery"), TEXT("vase"), TEXT("clay") });
	Ceramic.EffectMultipliers.Add(ShatterTags::Effect_Kinetic, 1.4f);
	MaterialClasses.Add(ShatterTags::Material_Ceramic, Ceramic);

	SizeClasses.Add(MakeSize(TEXT("Small"), 50.f, 0.5f, 1));
	SizeClasses.Add(MakeSize(TEXT("Medium"), 200.f, 1.f, 2));
	SizeClasses.Add(MakeSize(TEXT("Large"), 600.f, 1.6f, 2));
	SizeClasses.Add(MakeSize(TEXT("Architectural"), 100000.f, 2.5f, 3));

	UsageClasses.Add(MakeUsage(TEXT("Hero"), 1.5f, 2, true));
	UsageClasses.Add(MakeUsage(TEXT("Background"), 0.6f, 1, false));
	UsageClasses.Add(MakeUsage(TEXT("Cover"), 1.f, 3, true));
}

FName UShatterFractureSettings::GetCategoryName() const
{
	return TEXT("ShatterSmith");
}

const UShatterFractureSettings* UShatterFractureSettings::Get()
{
	return GetDefault<UShatterFractureSettings>();
}

const FShatterMaterialClass* UShatterFractureSettings::FindMaterialClass(const FGameplayTag& MaterialTag) const
{
	if (const FShatterMaterialClass* Found = MaterialClasses.Find(MaterialTag))
	{
		return Found;
	}
	return MaterialClasses.Find(DefaultMaterialClass);
}

const FShatterSizeClass* UShatterFractureSettings::FindSizeClass(float Size) const
{
	const FShatterSizeClass* Best = nullptr;
	const FShatterSizeClass* Biggest = nullptr;

	for (const FShatterSizeClass& SizeClass : SizeClasses)
	{
		if (!Biggest || SizeClass.MaxSize > Biggest->MaxSize)
		{
			Biggest = &SizeClass;
		}

		if (Size <= SizeClass.MaxSize && (!Best || SizeClass.MaxSize < Best->MaxSize))
		{
			Best = &SizeClass;
		}
	}

	return Best ? Best : Biggest;
}

const FShatterUsageClass* UShatterFractureSettings::FindUsageClass(FName UsageName) const
{
	return UsageClasses.FindByPredicate([UsageName](const FShatterUsageClass& Usage)
	{
		return Usage.Name == UsageName;
	});
}

#undef LOCTEXT_NAMESPACE
