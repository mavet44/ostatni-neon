#pragma once

#include "CoreMinimal.h"
#include "LastNeonTypes.generated.h"

/** Klasy postaci w Last Neon. Podwójna klasa odblokowuje się po 60 poziomie. */
UENUM(BlueprintType)
enum class ELastNeonClass : uint8
{
	None		UMETA(DisplayName = "Brak"),
	Zlomiarz	UMETA(DisplayName = "Złomiarz"),
	Runomanta	UMETA(DisplayName = "Runomanta"),
	Lowca		UMETA(DisplayName = "Łowca"),
	Technik		UMETA(DisplayName = "Technik"),
	Medyk		UMETA(DisplayName = "Medyk"),
	Wojownik	UMETA(DisplayName = "Wojownik"),
	Technomanta UMETA(DisplayName = "Technomanta (Echo)")
};

/** Tryby kamery przełączane jednym przyciskiem: FPP -> TPP -> izometryczna. */
UENUM(BlueprintType)
enum class ELastNeonCameraMode : uint8
{
	FirstPerson,
	ThirdPerson,
	Isometric
};

/** Zasoby zbierane w świecie. Destrukcja daje zasoby, nigdy XP. */
UENUM(BlueprintType)
enum class ELastNeonResource : uint8
{
	Wood		UMETA(DisplayName = "Drewno"),
	Stone		UMETA(DisplayName = "Kamień"),
	Scrap		UMETA(DisplayName = "Złom"),
	NeonShard	UMETA(DisplayName = "Odłamek neonu"),
	RuneDust	UMETA(DisplayName = "Pył runiczny"),
	Food		UMETA(DisplayName = "Żywność"),
	Medicine	UMETA(DisplayName = "Lekarstwo"),
	Coins		UMETA(DisplayName = "Monety")
};

/** Ścieżka losu gracza wynikająca z czynów. */
UENUM(BlueprintType)
enum class EFatePath : uint8
{
	Pure		UMETA(DisplayName = "Niewinny i czysty"),
	Neutral		UMETA(DisplayName = "Neutralny"),
	Guilty		UMETA(DisplayName = "Winny i nieczysty")
};

/** Czyny gracza analizowane przez NEON-a przy dostrajaniu fabuły. */
UENUM(BlueprintType)
enum class ELastNeonDeed : uint8
{
	HelpedSurvivor,
	SavedLife,
	SharedFood,
	StoleResource,
	DestroyedProperty,
	HarmedSurvivor,
	OfferedToNeon,
	DefiledNeonCore,
	CompletedQuest,
	FailedQuest,
	RescuedFromRubble,
	LootedRuins
};

/** Regiony Meta Universum (Polska, etap 4: cała Polska — miasta wojewódzkie). */
UENUM(BlueprintType)
enum class ELastNeonRegion : uint8
{
	BielskoBiala,
	Krakow,
	Wroclaw,
	Warszawa,
	Gdansk,
	Poznan,
	Lodz,
	Szczecin,
	Lublin,
	Katowice,
	Bialystok,
	Rzeszow,
	Torun,
	Bydgoszcz,
	Opole,
	Kielce,
	Olsztyn,
	GorzowWielkopolski,
	ZielonaGora
};

USTRUCT(BlueprintType)
struct FLastNeonItemSlot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	ELastNeonResource Resource = ELastNeonResource::Wood;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	int32 Count = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	bool bOccupied = false;
};

USTRUCT(BlueprintType)
struct FLastNeonQuestState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FName QuestId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString Title;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString Objective;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	bool bSharedForAllPlayers = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	bool bCompleted = false;
};

USTRUCT(BlueprintType)
struct FNeonSpeciesState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString Name;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	float Fitness = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	TArray<FString> Traits;
};

USTRUCT(BlueprintType)
struct FNeonRegionState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	ELastNeonRegion Region = ELastNeonRegion::BielskoBiala;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	int32 NeonLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	int32 MagicLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	int32 Danger = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	int32 Vegetation = 2;

	/**
	 * Aktywność sejsmiczna 0-10. Tylko regiony z aktywnością > 0 są strefami
	 * sejsmicznymi (decyzja admina Marcusa: trzęsienia ziemi NIE wszędzie,
	 * tylko w danych rejonach). Regiony z 0 są bezpieczne sejsmicznie.
	 * NEON może przesuwać aktywność między regionami, ale zawsze tylko
	 * część regionów jest sejsmiczna (mniejszość regionów; Bielsko-Biała
	 * i Wrocław są zawsze bezpieczne — decyzja admina Marcusa).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	int32 SeismicActivity = 0;
};

USTRUCT(BlueprintType)
struct FNeonWorldEvent
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString Title;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	ELastNeonRegion Region = ELastNeonRegion::BielskoBiala;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FDateTime OccurredAt;

	/** Czy wydarzenie jest trzęsieniem ziemi (tylko regiony sejsmiczne). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	bool bSeismic = false;

	/** Magnituda wstrząsu 1-9 (skala gry), gdy bSeismic. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	float Magnitude = 0.0f;
};

/** Polska nazwa regionu do UI i komunikatów NEON-a. */
inline FString GetLastNeonRegionDisplayName(ELastNeonRegion Region)
{
	switch (Region)
	{
	case ELastNeonRegion::BielskoBiala:	return TEXT("Bielsko-Biała");
	case ELastNeonRegion::Krakow:	return TEXT("Kraków");
	case ELastNeonRegion::Wroclaw:	return TEXT("Wrocław");
	case ELastNeonRegion::Warszawa:	return TEXT("Warszawa");
	case ELastNeonRegion::Gdansk:	return TEXT("Gdańsk");
	case ELastNeonRegion::Poznan:	return TEXT("Poznań");
	case ELastNeonRegion::Lodz:	return TEXT("Łódź");
	case ELastNeonRegion::Szczecin:	return TEXT("Szczecin");
	case ELastNeonRegion::Lublin:	return TEXT("Lublin");
	case ELastNeonRegion::Katowice:	return TEXT("Katowice");
	case ELastNeonRegion::Bialystok:	return TEXT("Białystok");
	case ELastNeonRegion::Rzeszow:	return TEXT("Rzeszów");
	case ELastNeonRegion::Torun:	return TEXT("Toruń");
	case ELastNeonRegion::Bydgoszcz:	return TEXT("Bydgoszcz");
	case ELastNeonRegion::Opole:	return TEXT("Opole");
	case ELastNeonRegion::Kielce:	return TEXT("Kielce");
	case ELastNeonRegion::Olsztyn:	return TEXT("Olsztyn");
	case ELastNeonRegion::GorzowWielkopolski:	return TEXT("Gorzów Wielkopolski");
	case ELastNeonRegion::ZielonaGora:	return TEXT("Zielona Góra");
	default:							return TEXT("Meta Universum");
	}
}

USTRUCT(BlueprintType)
struct FPlayerAccount
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString Username;

	/** Hash hasła (MD5 z solą nazwy użytkownika) — tylko beta lokalna; produkcja: backend kont. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString PasswordHash;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	bool bIsAdmin = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	ELastNeonClass PrimaryClass = ELastNeonClass::Runomanta;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	ELastNeonRegion StartRegion = ELastNeonRegion::BielskoBiala;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FDateTime CreatedAt;
};
