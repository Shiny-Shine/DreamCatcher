#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Templates/SubclassOf.h"
#include "DCDifficultyData.generated.h"

class UGameplayEffect;
class UDCInventoryItemDefinition;

UENUM(BlueprintType)
enum class EDCDifficulty : uint8
{
	Easy UMETA(DisplayName="쉬움"),
	Normal UMETA(DisplayName="보통"),
	Hard UMETA(DisplayName="어려움")
};

/** One player weapon that difficulty presets must provide values for. */
USTRUCT(BlueprintType)
struct DREAMCATCHER_API FDCDifficultyWeapon
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon", meta=(DisplayName="무기 아이템"))
	TSubclassOf<UDCInventoryItemDefinition> Item;
	/** The GameplayEffect this weapon's fire ability applies; it identifies the weapon at hit time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon", meta=(DisplayName="피해 효과"))
	TSubclassOf<UGameplayEffect> DamageEffect;
};

/** One player weapon's values in one difficulty. */
USTRUCT(BlueprintType)
struct DREAMCATCHER_API FDCDifficultyWeaponValues
{
	GENERATED_BODY()

	/** Must also be listed in the difficulty catalog's Weapons. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon", meta=(DisplayName="무기 아이템"))
	TSubclassOf<UDCInventoryItemDefinition> Item;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon", meta=(ClampMin="0", DisplayName="피해"))
	float Damage = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon", meta=(ClampMin="0", DisplayName="시작 장전량"))
	int32 LoadedAmmo = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon", meta=(ClampMin="0", DisplayName="예비탄"))
	int32 SpareAmmo = 0;
};

/**
 * Absolute base damage, before the existing hit-zone, distance and armor rules.
 * In story stages these values replace the Experience and weapon GameplayEffect base damage.
 */
USTRUCT(BlueprintType)
struct DREAMCATCHER_API FDCDifficultyValues
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage", meta=(ClampMin="0", DisplayName="일반 적 피해"))
	float EnemyDamage = 10.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage", meta=(ClampMin="0", DisplayName="보스 직선 피해"))
	float BossLineDamage = 34.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage", meta=(ClampMin="0", DisplayName="보스 지면 피해"))
	float BossGroundDamage = 50.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapons", meta=(DisplayName="플레이어 무기", TitleProperty="Item"))
	TArray<FDCDifficultyWeaponValues> PlayerWeapons;

	const FDCDifficultyWeaponValues* FindWeapon(TSubclassOf<UDCInventoryItemDefinition> Item) const;
	/** Requires exactly one row per catalog weapon, within that weapon's magazine capacity. */
	bool Validate(TConstArrayView<FDCDifficultyWeapon> Weapons, FString& OutError) const;
};

/** Save edits here, then start a NEW story. A running story keeps its copied values. */
UCLASS(BlueprintType)
class DREAMCATCHER_API UDCDifficultyPreset : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Difficulty", meta=(ShowOnlyInnerProperties))
	FDCDifficultyValues Values;
};

/** Shared opt-in reference on the frontend and the three production story modes. */
UCLASS(BlueprintType)
class DREAMCATCHER_API UDCDifficultyCatalog : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presets") TObjectPtr<UDCDifficultyPreset> Easy;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presets") TObjectPtr<UDCDifficultyPreset> Normal;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presets") TObjectPtr<UDCDifficultyPreset> Hard;
	/** Add a weapon here and one row for it in every preset; no code change is needed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapons", meta=(DisplayName="플레이어 무기", TitleProperty="Item"))
	TArray<FDCDifficultyWeapon> Weapons;

	const UDCDifficultyPreset* GetPreset(EDCDifficulty Difficulty) const;
	bool Validate(FString& OutError) const;
	UFUNCTION(BlueprintPure, Category="Difficulty") FString GetValidationError() const;
};
