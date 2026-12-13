#pragma once

#include "CoreMinimal.h"
#include "LastNeonTypes.h"
#include "WeaponTypes.generated.h"

/**
 * System broni Last Neon (decyzja Wiktora): broń biała, dystansowa
 * (łuki/kusze/broń palna postapo) i magiczna/runy. Crafting, ulepszanie,
 * amunicja i efekty żywiołów (ogień, woda, neon). Broń integruje się
 * z klasami postaci, hotbarem/inwentarzem i craftingiem artefaktów.
 *
 * Wolność zabijania: każda broń może zabić każdego NPC i każde
 * stworzenie — świat nie blokuje obrażeń, tylko rozlicza konsekwencje
 * (los, karma NEON-a, plotka, kontrakty).
 */

/** Kategoria broni (bonus klasowy: Wojownik/Łowca/Runomanta/Technik). */
UENUM(BlueprintType)
enum class EWeaponCategory : uint8
{
	Melee	UMETA(DisplayName = "Biała"),
	Ranged	UMETA(DisplayName = "Dystansowa"),
	Magic	UMETA(DisplayName = "Magiczna/runy")
};

/** Konkretny rodzaj broni. */
UENUM(BlueprintType)
enum class EWeaponKind : uint8
{
	Sword		UMETA(DisplayName = "Miecz"),
	Axe			UMETA(DisplayName = "Topór"),
	Spear		UMETA(DisplayName = "Włócznia"),
	Machete		UMETA(DisplayName = "Maczeta"),
	Bow			UMETA(DisplayName = "Łuk"),
	Crossbow	UMETA(DisplayName = "Kusza"),
	Pistol		UMETA(DisplayName = "Pistolet postapo"),
	Rifle		UMETA(DisplayName = "Karabin postapo"),
	Shotgun		UMETA(DisplayName = "Strzelba postapo"),
	RuneStaff	UMETA(DisplayName = "Laska runiczna"),
	RuneWand	UMETA(DisplayName = "Różdżka runiczna"),
	NeonBlade	UMETA(DisplayName = "Neonowe ostrze")
};

/** Żywioł broni: ogień pali, woda spowalnia i moczy, neon łańcuchuje. */
UENUM(BlueprintType)
enum class EWeaponElement : uint8
{
	None	UMETA(DisplayName = "Brak"),
	Fire	UMETA(DisplayName = "Ogień"),
	Water	UMETA(DisplayName = "Woda"),
	Neon	UMETA(DisplayName = "Neon")
};

/** Amunicja broni dystansowej i magicznej. */
UENUM(BlueprintType)
enum class EAmmoType : uint8
{
	None		UMETA(DisplayName = "Brak"),
	Arrow		UMETA(DisplayName = "Strzały"),
	Bolt		UMETA(DisplayName = "Bełty"),
	Bullet		UMETA(DisplayName = "Naboje"),
	RuneCharge	UMETA(DisplayName = "Ładunki runiczne")
};

/** Trucizny gildii zabójców (crafting, zatruwanie broni). */
UENUM(BlueprintType)
enum class EPoisonType : uint8
{
	None		UMETA(DisplayName = "Brak"),
	Weak		UMETA(DisplayName = "Słaba trucizna"),
	Strong		UMETA(DisplayName = "Silna trucizna"),
	RunePoison	UMETA(DisplayName = "Trucizna runiczna")
};

/** Definicja broni w katalogu (crafting + statystyki bazowe). */
USTRUCT(BlueprintType)
struct FWeaponDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName WeaponId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EWeaponCategory Category = EWeaponCategory::Melee;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EWeaponKind Kind = EWeaponKind::Sword;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float BaseDamage = 12.0f;

	/** Zasięg skutecznego ataku (cm); biała krótki, dystansowa długi. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float RangeCm = 220.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float CooldownSeconds = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EAmmoType AmmoType = EAmmoType::None;

	/** Koszt energii (biała/dystansowa) albo many (magiczna) na atak. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float EnergyCost = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float ManaCost = 0.0f;

	/** Wymagane punkty umiejętności/intelektu (progresja klas). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 RequiredSkillPoints = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 RequiredIntellectPoints = 0;

	/** Koszt craftingu (zasoby inwentarza). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<ELastNeonResource, int32> CraftCost;
};

/** Broń posiadana przez gracza: poziom ulepszenia, żywioł, trucizna. */
USTRUCT(BlueprintType)
struct FOwnedWeapon
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FName WeaponId = NAME_None;

	/** Poziom ulepszenia 0..5 (+12% obrażeń na poziom). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	int32 UpgradeLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	EWeaponElement Element = EWeaponElement::None;

	/** Pozostałe ładunki trucizny na ostrzu (0 = brak). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	int32 PoisonCharges = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	EPoisonType PoisonType = EPoisonType::None;
};

/** Wynik ataku bronią (UI, log, weryfikacja kontraktów). */
USTRUCT(BlueprintType)
struct FWeaponAttackResult
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bHit = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float DamageDealt = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EWeaponElement ElementApplied = EWeaponElement::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bPoisonApplied = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bTargetKilled = false;

	/** Atak cichy (skradanie, brak świadków): NEON zna prawdę, plotka nie. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bSilent = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString FailReason;
};

/** Polska nazwa kategorii broni. */
inline FString GetWeaponCategoryDisplayName(EWeaponCategory Category)
{
	switch (Category)
	{
	case EWeaponCategory::Melee:	return TEXT("Broń biała");
	case EWeaponCategory::Ranged:	return TEXT("Broń dystansowa");
	case EWeaponCategory::Magic:	return TEXT("Broń magiczna/runy");
	default:						return TEXT("Broń");
	}
}

/** Polska nazwa żywiołu broni. */
inline FString GetWeaponElementDisplayName(EWeaponElement Element)
{
	switch (Element)
	{
	case EWeaponElement::Fire:	return TEXT("Ogień");
	case EWeaponElement::Water:	return TEXT("Woda");
	case EWeaponElement::Neon:	return TEXT("Neon");
	default:					return TEXT("Brak");
	}
}

/** Polska nazwa amunicji. */
inline FString GetAmmoDisplayName(EAmmoType Ammo)
{
	switch (Ammo)
	{
	case EAmmoType::Arrow:		return TEXT("Strzały");
	case EAmmoType::Bolt:		return TEXT("Bełty");
	case EAmmoType::Bullet:		return TEXT("Naboje");
	case EAmmoType::RuneCharge:	return TEXT("Ładunki runiczne");
	default:					return TEXT("Brak");
	}
}

/** Polska nazwa trucizny. */
inline FString GetPoisonDisplayName(EPoisonType Poison)
{
	switch (Poison)
	{
	case EPoisonType::Weak:			return TEXT("Słaba trucizna");
	case EPoisonType::Strong:		return TEXT("Silna trucizna");
	case EPoisonType::RunePoison:	return TEXT("Trucizna runiczna");
	default:						return TEXT("Brak");
	}
}
