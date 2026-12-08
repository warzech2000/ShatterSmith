#include "Pipeline/ShatterFracturePlan.h"

#include "Settings/ShatterFractureSettings.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsEngine/BodySetup.h"

namespace
{
	void CollectPhysicalMaterials(const UStaticMesh* Mesh, TArray<const UPhysicalMaterial*>& OutMaterials)
	{
		if (const UBodySetup* BodySetup = Mesh->GetBodySetup())
		{
			if (BodySetup->PhysMaterial)
			{
				OutMaterials.Add(BodySetup->PhysMaterial);
			}
		}

		for (const FStaticMaterial& StaticMaterial : Mesh->GetStaticMaterials())
		{
			if (!StaticMaterial.MaterialInterface) continue;

			if (const UPhysicalMaterial* PhysMaterial = StaticMaterial.MaterialInterface->GetPhysicalMaterial())
			{
				OutMaterials.AddUnique(PhysMaterial);
			}
		}
	}

	void SplitWords(const FString& Name, TArray<FString>& OutWords)
	{
		FString Word;
		TCHAR Previous = 0;

		for (TCHAR Char : Name)
		{
			const bool bSeparator = !FChar::IsAlnum(Char);
			const bool bCaseBreak = FChar::IsUpper(Char) && FChar::IsLower(Previous);
			const bool bDigitBreak = FChar::IsDigit(Char) != FChar::IsDigit(Previous) && Previous != 0;

			if ((bSeparator || bCaseBreak || bDigitBreak) && !Word.IsEmpty())
			{
				OutWords.Add(Word.ToLower());
				Word.Reset();
			}

			if (!bSeparator)
			{
				Word.AppendChar(Char);
			}

			Previous = bSeparator ? 0 : Char;
		}

		if (!Word.IsEmpty())
		{
			OutWords.Add(Word.ToLower());
		}
	}

	void CollectWords(const UStaticMesh* Mesh, TArray<FString>& OutWords)
	{
		SplitWords(Mesh->GetName(), OutWords);

		for (const FStaticMaterial& StaticMaterial : Mesh->GetStaticMaterials())
		{
			SplitWords(StaticMaterial.MaterialSlotName.ToString(), OutWords);

			if (StaticMaterial.MaterialInterface)
			{
				SplitWords(StaticMaterial.MaterialInterface->GetName(), OutWords);
			}
		}
	}
}

FShatterFracturePlan FShatterFracturePlan::Make(const UStaticMesh* Mesh, FName Usage)
{
	const UShatterFractureSettings* Settings = UShatterFractureSettings::Get();

	FShatterFracturePlan Plan;
	if (!Mesh) return Plan;

	Plan.MaterialClass = DetectMaterialClass(Mesh);
	Plan.MeshSize = GetMeshSize(Mesh);
	Plan.UsageClass = Usage.IsNone() ? Settings->DefaultUsage : Usage;
	Plan.Params.RandomSeed = static_cast<int32>(GetTypeHash(Mesh->GetFName()));

	float PieceCount = Plan.Params.PieceCount;

	if (const FShatterMaterialClass* Material = Settings->FindMaterialClass(Plan.MaterialClass))
	{
		PieceCount = Material->BasePieceCount;
		Plan.StrengthMultiplier = Material->StrengthMultiplier;
	}

	if (const FShatterSizeClass* Size = Settings->FindSizeClass(Plan.MeshSize))
	{
		Plan.SizeClass = Size->Name;
		PieceCount *= Size->PieceCountScale;
	}

	if (const FShatterUsageClass* UsageClass = Settings->FindUsageClass(Plan.UsageClass))
	{
		PieceCount *= UsageClass->PieceCountScale;
	}

	Plan.Params.PieceCount = FMath::Max(FMath::RoundToInt(PieceCount), 2);

	return Plan;
}

FGameplayTag FShatterFracturePlan::DetectMaterialClass(const UStaticMesh* Mesh)
{
	const UShatterFractureSettings* Settings = UShatterFractureSettings::Get();
	if (!Mesh) return Settings->DefaultMaterialClass;

	TArray<const UPhysicalMaterial*> PhysMaterials;
	CollectPhysicalMaterials(Mesh, PhysMaterials);

	for (const TPair<FGameplayTag, FShatterMaterialClass>& Pair : Settings->MaterialClasses)
	{
		for (const TSoftObjectPtr<UPhysicalMaterial>& ClassMaterial : Pair.Value.PhysicalMaterials)
		{
			const UPhysicalMaterial* Loaded = ClassMaterial.LoadSynchronous();
			if (Loaded && PhysMaterials.Contains(Loaded))
			{
				return Pair.Key;
			}
		}
	}

	TArray<FString> Words;
	CollectWords(Mesh, Words);

	for (const FString& Word : Words)
	{
		for (const TPair<FGameplayTag, FShatterMaterialClass>& Pair : Settings->MaterialClasses)
		{
			for (const FString& Keyword : Pair.Value.NameKeywords)
			{
				if (!Keyword.IsEmpty() && Word.StartsWith(Keyword, ESearchCase::IgnoreCase))
				{
					return Pair.Key;
				}
			}
		}
	}

	return Settings->DefaultMaterialClass;
}

float FShatterFracturePlan::GetMeshSize(const UStaticMesh* Mesh)
{
	if (!Mesh) return 0.f;

	return Mesh->GetBoundingBox().GetSize().GetMax();
}

FString FShatterFracturePlan::ToString() const
{
	return FString::Printf(TEXT("material %s, size %s (%.0f cm), usage %s, %d pieces"),
		*MaterialClass.ToString(), *SizeClass.ToString(), MeshSize, *UsageClass.ToString(), Params.PieceCount);
}
