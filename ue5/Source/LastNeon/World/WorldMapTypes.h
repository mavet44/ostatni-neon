#pragma once

#include "CoreMinimal.h"
#include "Math/Box.h"
#include "LastNeonTypes.h"
#include "WorldMapTypes.generated.h"

/**
 * Typy mapy świata Meta Universum (projekt Last Neon).
 *
 * Mapa Polski składa się z 5 regionów (ELastNeonRegion), z których każdy
 * zajmuje kwadrat 80000 x 80000 cm (800 m) w jednostkach UE. Układ osi:
 * +X = północ, +Y = wschód, +Z = góra (konwencja UE). Definicje regionów
 * buduje UWorldMapSubsystem; ten nagłówek zawiera wyłącznie typy danych.
 *
 * Sejsmika (decyzja admina Marcusa): trzęsienia ziemi występują TYLKO
 * w regionach sejsmicznych (SeismicActivity > 0 w stanie NEON-a).
 * Startowo sejsmiczne są Kraków (5), Warszawa (7) i Gdańsk (3);
 * Bielsko-Biała i Wrocław mają 0 i są bezpieczne. NEON może przesuwać
 * aktywność między regionami (zawsze 1-3 regiony sejsmiczne z 5),
 * dlatego żywy stan zawsze bierzemy z UNeonWorldSubsystem, a wartości
 * Base* w definicji regionu są jedynie stanem startowym / awaryjnym.
 */

/** Biom regionu — steruje wyglądem terenu i doborem obiektów proceduralnych. */
UENUM(BlueprintType)
enum class EWorldBiome : uint8
{
	Forest			UMETA(DisplayName = "Las"),
	RuinsCity		UMETA(DisplayName = "Ruiny miasta"),
	Coast			UMETA(DisplayName = "Wybrzeże"),
	Mountains		UMETA(DisplayName = "Góry"),
	NeonWasteland	UMETA(DisplayName = "Neonowe pustkowie"),
	RiverValley		UMETA(DisplayName = "Dolina rzeki")
};

/** Rodzaj punktu zainteresowania (POI) na mapie Meta Universum. */
UENUM(BlueprintType)
enum class EPOIType : uint8
{
	NeonHouse		UMETA(DisplayName = "Dom NEON-a"),
	SurvivorCamp	UMETA(DisplayName = "Obóz ocalałych"),
	Market			UMETA(DisplayName = "Rynek"),
	RuneCircle		UMETA(DisplayName = "Krąg runiczny"),
	Portal			UMETA(DisplayName = "Portal"),
	Ruins			UMETA(DisplayName = "Ruiny"),
	AnomalyZone		UMETA(DisplayName = "Strefa anomalii"),
	SpawnPoint		UMETA(DisplayName = "Punkt startowy")
};

/**
 * Punkt zainteresowania świata: Dom NEON-a, obóz, rynek, krąg runiczny itd.
 * POI z bSeismicZoneOnly = true (np. szczeliny runiczne) są aktywne tylko
 * wtedy, gdy ich region jest aktualnie strefą sejsmiczną — NEON przesuwa
 * aktywność sejsmiczną, więc aktywność POI może się zmieniać w czasie gry.
 */
USTRUCT(BlueprintType)
struct FWorldPOI
{
	GENERATED_BODY()

	/** Unikalna nazwa techniczna POI, np. "NeonHouse_Bielsko". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName Name = NAME_None;

	/** Polska nazwa do UI i minimapy. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EPOIType Type = EPOIType::Ruins;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ELastNeonRegion Region = ELastNeonRegion::BielskoBiala;

	/** Pozycja w świecie (cm). Z = wysokość terenu odniesienia regionu. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FVector Location = FVector::ZeroVector;

	/** Czy POI istnieje tylko w strefie sejsmicznej (szczeliny runiczne). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bSeismicZoneOnly = false;
};

/**
 * Bazowe liczby obiektów proceduralnych regionu (przed skalowaniem
 * żywym stanem NEON-a: roślinnością, magią, zagrożeniem i sejsmiką).
 * Generator skaluje te wartości — patrz AProceduralWorldGenerator.
 */
USTRUCT(BlueprintType)
struct FRegionSpawnSettings
{
	GENERATED_BODY()

	/** Drzewa przy Vegetation = 4 (skala: 0.25 + 0.25 * Vegetation). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn")
	int32 TreeCount = 160;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn")
	int32 RockCount = 40;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn")
	int32 RuinCount = 12;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn")
	int32 WreckCount = 10;

	/** Kamienie runiczne — tylko regiony z MagicLevel >= 2. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn")
	int32 RuneStoneCount = 8;

	/** Szczeliny runiczne — TYLKO regiony sejsmiczne (SeismicActivity > 0). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn")
	int32 SeismicCrackCount = 10;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn")
	int32 WolfCount = 6;

	/** Golemy strażnicze — spawnowane przy POI ruin. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn")
	int32 GolemCount = 2;

	/** Świetliki runiczne — tylko regiony z MagicLevel >= 2. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn")
	int32 FireflyCount = 12;

	/** Kruki runiczne — Gdańsk albo regiony o wysokiej magii (MagicLevel >= 4). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn")
	int32 CrowCount = 3;
};

/**
 * Definicja regionu mapy: granice, biom, stan startowy, POI i sąsiedzi.
 * Wartości Base* odzwierciedlają startowy stan świata z UNeonWorldSubsystem
 * i służą jako fallback, gdy podsystem NEON-a jest niedostępny.
 */
USTRUCT(BlueprintType)
struct FRegionDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ELastNeonRegion Region = ELastNeonRegion::BielskoBiala;

	/** Polska nazwa regionu do UI. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString DisplayName;

	/** Granice regionu (80000 x 80000 cm). Przynależność punktu liczona w XY. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FBox Bounds = FBox(FVector(-40000.0f, -40000.0f, -5000.0f), FVector(40000.0f, 40000.0f, 20000.0f));

	/** Środek regionu; Z = wysokość odniesienia terenu (generator robi trace). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FVector Center = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EWorldBiome Biome = EWorldBiome::Forest;

	/** Startowy poziom neonu 0-10 (żywy stan: UNeonWorldSubsystem). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 BaseNeonLevel = 1;

	/** Startowy poziom magii 0-10. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 BaseMagicLevel = 1;

	/** Startowe zagrożenie 0-10. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 BaseDanger = 1;

	/** Startowa roślinność 0-10. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 BaseVegetation = 2;

	/**
	 * Startowa aktywność sejsmiczna 0-10. > 0 = strefa sejsmiczna
	 * (tylko tam trzęsienia ziemi i szczeliny runiczne).
	 * Start: Kraków 5, Warszawa 7, Gdańsk 3; Bielsko-Biała i Wrocław 0.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 BaseSeismicActivity = 0;

	/** Punkty zainteresowania regionu (obozy, rynki, Dom NEON-a...). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FWorldPOI> POIs;

	/** Punkty startowe gracza w regionie (przy obozie ocalałych). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FVector> SpawnPoints;

	/** Regiony sąsiadujące geograficznie (streaming: region gracza + sąsiedzi). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<ELastNeonRegion> Neighbors;

	/** Bazowe liczby obiektów proceduralnych regionu. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FRegionSpawnSettings SpawnSettings;
};

/** Polska nazwa biomu do UI. */
inline FString GetWorldBiomeDisplayName(EWorldBiome Biome)
{
	switch (Biome)
	{
	case EWorldBiome::Forest:			return TEXT("Las");
	case EWorldBiome::RuinsCity:		return TEXT("Ruiny miasta");
	case EWorldBiome::Coast:			return TEXT("Wybrzeże");
	case EWorldBiome::Mountains:		return TEXT("Góry");
	case EWorldBiome::NeonWasteland:	return TEXT("Neonowe pustkowie");
	case EWorldBiome::RiverValley:		return TEXT("Dolina rzeki");
	default:							return TEXT("Meta Universum");
	}
}

/** Polska nazwa rodzaju POI do UI i minimapy. */
inline FString GetPOITypeDisplayName(EPOIType Type)
{
	switch (Type)
	{
	case EPOIType::NeonHouse:		return TEXT("Dom NEON-a");
	case EPOIType::SurvivorCamp:	return TEXT("Obóz ocalałych");
	case EPOIType::Market:			return TEXT("Rynek");
	case EPOIType::RuneCircle:		return TEXT("Krąg runiczny");
	case EPOIType::Portal:			return TEXT("Portal");
	case EPOIType::Ruins:			return TEXT("Ruiny");
	case EPOIType::AnomalyZone:		return TEXT("Strefa anomalii");
	case EPOIType::SpawnPoint:		return TEXT("Punkt startowy");
	default:						return TEXT("Punkt zainteresowania");
	}
}

/**
 * Nazwa techniczna regionu (tag PlayerStart na mapie, ID obiektów generatora).
 * Odpowiada nazwie wartości enuma ELastNeonRegion, np. "BielskoBiala".
 */
inline FName GetLastNeonRegionTagName(ELastNeonRegion Region)
{
	switch (Region)
	{
	case ELastNeonRegion::BielskoBiala:	return FName(TEXT("BielskoBiala"));
	case ELastNeonRegion::Krakow:		return FName(TEXT("Krakow"));
	case ELastNeonRegion::Wroclaw:		return FName(TEXT("Wroclaw"));
	case ELastNeonRegion::Warszawa:		return FName(TEXT("Warszawa"));
	case ELastNeonRegion::Gdansk:		return FName(TEXT("Gdansk"));
	default:							return FName(TEXT("BielskoBiala"));
	}
}
