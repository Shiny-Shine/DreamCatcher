#include "Data/Difficulty/DCDifficultyData.h"

#include "GameplayEffect.h"
#include "Inventory/DCInventoryFragment_SetStats.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(DCDifficultyData)

namespace DCDifficultyData
{
int32 GetMagazineCapacity(TSubclassOf<UDCInventoryItemDefinition> ItemClass)
{
	const UDCInventoryItemDefinition* Definition = ItemClass.GetDefaultObject();
	const UDCInventoryFragment_SetStats* Stats = Definition ? Cast<UDCInventoryFragment_SetStats>(
		Definition->FindFragmentByClass(UDCInventoryFragment_SetStats::StaticClass())) : nullptr;
	return Stats ? Stats->GetItemStatByTag(FGameplayTag::RequestGameplayTag(TEXT("Lyra.ShooterGame.Weapon.MagazineSize"))) : 0;
}
}

const FDCDifficultyWeaponValues* FDCDifficultyValues::FindWeapon(TSubclassOf<UDCInventoryItemDefinition> Item) const
{
	return Item ? PlayerWeapons.FindByPredicate([Item](const FDCDifficultyWeaponValues& Row) { return Row.Item == Item; }) : nullptr;
}

bool FDCDifficultyValues::Validate(TConstArrayView<FDCDifficultyWeapon> Weapons, FString& OutError) const
{
	OutError.Reset();
	for (float Damage : { EnemyDamage, BossLineDamage, BossGroundDamage })
	{
		if (!FMath::IsFinite(Damage) || Damage < 0.f)
		{
			OutError = TEXT("Damage must be finite and nonnegative."); return false;
		}
	}
	if (PlayerWeapons.Num() != Weapons.Num())
	{
		OutError = FString::Printf(TEXT("Expected one row per catalog weapon (%d), found %d."), Weapons.Num(), PlayerWeapons.Num());
		return false;
	}
	for (const FDCDifficultyWeapon& Weapon : Weapons)
	{
		// Equal counts plus a match for every distinct catalog weapon also excludes duplicate rows.
		const FDCDifficultyWeaponValues* Row = FindWeapon(Weapon.Item);
		if (!Row)
		{
			OutError = FString::Printf(TEXT("Missing values for %s."), *GetNameSafe(Weapon.Item.Get())); return false;
		}
		if (!FMath::IsFinite(Row->Damage) || Row->Damage < 0.f)
		{
			OutError = FString::Printf(TEXT("%s: damage must be finite and nonnegative."), *GetNameSafe(Weapon.Item.Get())); return false;
		}
		const int32 Capacity = DCDifficultyData::GetMagazineCapacity(Weapon.Item);
		if (Capacity <= 0 || Row->LoadedAmmo < 0 || Row->LoadedAmmo > Capacity || Row->SpareAmmo < 0)
		{
			OutError = FString::Printf(TEXT("%s: loaded ammo must fit the magazine (%d); reserve ammo must be nonnegative."),
				*GetNameSafe(Weapon.Item.Get()), Capacity);
			return false;
		}
	}
	return true;
}

const UDCDifficultyPreset* UDCDifficultyCatalog::GetPreset(EDCDifficulty Difficulty) const
{
	switch (Difficulty)
	{
	case EDCDifficulty::Easy: return Easy;
	case EDCDifficulty::Normal: return Normal;
	case EDCDifficulty::Hard: return Hard;
	default: return nullptr;
	}
}

bool UDCDifficultyCatalog::Validate(FString& OutError) const
{
	OutError.Reset();
	if (!Easy || !Normal || !Hard || Easy == Normal || Easy == Hard || Normal == Hard)
	{
		OutError = TEXT("Assign three distinct presets."); return false;
	}
	if (Weapons.IsEmpty()) { OutError = TEXT("List at least one player weapon."); return false; }
	TSet<const UClass*> Items, Effects;
	for (const FDCDifficultyWeapon& Weapon : Weapons)
	{
		bool bDuplicateItem = false, bDuplicateEffect = false;
		Items.Add(Weapon.Item.Get(), &bDuplicateItem);
		Effects.Add(Weapon.DamageEffect.Get(), &bDuplicateEffect);
		if (!Weapon.Item || !Weapon.DamageEffect || bDuplicateItem || bDuplicateEffect)
		{
			OutError = TEXT("Every weapon needs its own item definition and damage effect."); return false;
		}
	}
	for (const UDCDifficultyPreset* Preset : { Easy.Get(), Normal.Get(), Hard.Get() })
	{
		if (!Preset->Values.Validate(Weapons, OutError))
		{
			OutError = Preset->GetPathName() + TEXT(": ") + OutError; return false;
		}
	}
	return true;
}

FString UDCDifficultyCatalog::GetValidationError() const
{
	FString Error; Validate(Error); return Error;
}
