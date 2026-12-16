#include "Pipeline/ShatterFracturePlan.h"

#include "Settings/ShatterFractureSettings.h"
#include "Settings/ShatterPerformanceSettings.h"
#include "Settings/ShatterSettings.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Crc.h"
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
	Plan.Params.RandomSeed = FCrc::StrCrc32(*Mesh->GetName()) % 100000;
	Plan.Params.PiecesPerSplit = Settings->PiecesPerSplit;
	Plan.Params.MinSplitSize = Settings->MinSplitSize;

	float PieceCount = Plan.Params.PieceCount;

	if (const FShatterMaterialClass* Material = Settings->FindMaterialClass(Plan.MaterialClass))
	{
		Plan.Params.Method = Material->FractureMethod;
		PieceCount = Material->BasePieceCount;
		Plan.StrengthMultiplier = Material->StrengthMultiplier;
	}

	if (const FShatterSizeClass* Size = Settings->FindSizeClass(Plan.MeshSize))
	{
		Plan.SizeClass = Size->Name;
		Plan.Params.FractureLevels = Size->FractureLevels;
		PieceCount *= Size->PieceCountScale;
	}

	if (const FShatterUsageClass* UsageClass = Settings->FindUsageClass(Plan.UsageClass))
	{
		PieceCount *= UsageClass->PieceCountScale;
	}

	// asset is shared by all qualities, so hulls go down to the smallest size any of them wants
	auto Performance = UShatterPerformanceSettings::Get();
	Plan.Params.MinCollisionSize = Performance->GetQualityPreset(EShatterQuality::Low).MinCollisionPieceSize;
	for (int32 i = 1; i <= (int32)EShatterQuality::Epic; i++)
	{
		Plan.Params.MinCollisionSize = FMath::Min(Plan.Params.MinCollisionSize, Performance->GetQualityPreset((EShatterQuality)i).MinCollisionPieceSize);
	}

	if (const FShatterGroupSettings* Group = UShatterPerformanceSettings::Get()->FindGroup(UShatterSettings::Get()->DefaultGroup))
	{
		Plan.Params.MaxPieces = FMath::Max(Group->MaxPieces, 2);
		if (Group->bOverrideMinCollisionSize) Plan.Params.MinCollisionSize = Group->MinCollisionPieceSize;
	}

	Plan.Params.PieceCount = FMath::Clamp(FMath::RoundToInt(PieceCount), 2, Plan.Params.MaxPieces);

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
	return FString::Printf(TEXT("material %s, size %s (%.0f cm), usage %s, %s fracture, %d pieces on first break, %d level(s), up to %d pieces"),
		*MaterialClass.ToString(), *SizeClass.ToString(), MeshSize, *UsageClass.ToString(), *UEnum::GetDisplayValueAsText(Params.Method).ToString(), Params.PieceCount, Params.FractureLevels, Params.MaxPieces);
}
