#pragma once

#include "CoreMinimal.h"
#include "Math/Box.h"
#include "LastNeonTypes.h"
#include "WorldMapTypes.generated.h"

/**
 * Typy mapy świata Meta Universum (projekt Last Neon).
 *
 * Mapa Polski (etap 4, decyzja NEON-a z pokolenia 4) składa się z 19
 * regionów (ELastNeonRegion — wszystkie miasta wojewódzkie), z których
 * każdy zajmuje kwadrat 150000 x 150000 cm (1,5 km) w jednostkach UE.
 * SKALA ŚWIATA (decyzja admina Marcusa): cały świat to 7,5 x 7,5 km,
 * obwód ok. 30 km — przy prędkości chodzenia ok. 6 km/h (167 cm/s)
 * obejście świata dookoła pieszo zajmuje ok. 5 godzin; sprint
 * (ok. 15 km/h) skraca to do ok. 2 godzin.
 * Świat jest ARCHIPELAGIEM (decyzja Wiktora): 19 regionów na 7 wyspach
 * rozdzielonych morzem — Wyspa Południowa (Bielsko-Biała, Katowice,
 * Kraków, Rzeszów), Centralna (Warszawa, Łódź), Zachodnia (Wrocław,
 * Poznań, Opole, Gorzów, Zielona Góra), Północna (Gdańsk, Szczecin,
 * Bydgoszcz, Toruń), Jezior (Olsztyn), Puszczy (Białystok) i Wschodnia
 * (Lublin, Kielce). Miasta są wyspami cywilizacji w zieleni i wodzie:
 * natura dominuje (lasy, puszcza, rzeki, jeziora, morze), a brutalistyczne
 * ruiny porasta roślinność. Podróże między wyspami: statki z portów
 * (trasy morskie), mosty między bliskimi wyspami i portale NEON-a jako
 * rzadka alternatywa. World Partition strumieniuje komórki per wyspa;
 * morze jest otwartą wodą bez ekranów ładowania. Zwiedzenie całego
 * archipelagu zajmuje ok. 5 godzin. Układ osi:
 * +X = północ, +Y = wschód, +Z = góra (konwencja UE). Definicje regionów
 * buduje UWorldMapSubsystem; ten nagłówek zawiera wyłącznie typy danych.
 *
 * Sejsmika (decyzja admina Marcusa): trzęsienia ziemi występują TYLKO
 * w regionach sejsmicznych (SeismicActivity > 0 w stanie NEON-a).
 * Startowo sejsmiczne są Kraków (5), Warszawa (7) i Gdańsk (3);
 * Bielsko-Biała i Wrocław mają 0 i są bezpieczne. NEON może przesuwać
 * aktywność między regionami (zawsze tylko mniejszość regionów jest
 * sejsmiczna; Bielsko-Biała i Wrocław zawsze bezpieczne),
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
	RiverValley		UMETA(DisplayName = "Dolina rzeki"),
	Plains			UMETA(DisplayName = "Niziny"),
	Lakes			UMETA(DisplayName = "Pojezierze"),
	IndustrialRuins	UMETA(DisplayName = "Ruiny przemysłowe"),
	Highlands		UMETA(DisplayName = "Wyżyny"),
	PrimevalForest	UMETA(DisplayName = "Puszcza")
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
	SpawnPoint		UMETA(DisplayName = "Punkt startowy"),
	Town			UMETA(DisplayName = "Miasteczko"),
	Village			UMETA(DisplayName = "Wioska"),
	Viewpoint		UMETA(DisplayName = "Punkt widokowy"),
	LakeShore		UMETA(DisplayName = "Brzeg jeziora"),
	RiverCrossing	UMETA(DisplayName = "Przeprawa rzeczna"),
	MountainPeak	UMETA(DisplayName = "Szczyt górski"),
	Port			UMETA(DisplayName = "Port"),
	BountyBoard		UMETA(DisplayName = "Tablica ogłoszeń łowców"),
	GuildHideout	UMETA(DisplayName = "Kryjówka gildii zabójców"),
	Lighthouse		UMETA(DisplayName = "Latarnia morska"),
	Shipyard		UMETA(DisplayName = "Stocznia"),
	SeaShrine		UMETA(DisplayName = "Kapliczka morska"),
	Waterfall		UMETA(DisplayName = "Wodospad")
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

	/** Wyspa regionu (archipelag Meta Universum). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EIslandId Island = EIslandId::South;

	/** Region nadmorski wyspy (plaże, klify, porty, latarnie). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bCoastal = true;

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

	/** Budynki miasteczek powiatowych (klastry ruin wokół POI Town). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn")
	int32 TownBuildingCount = 24;

	/** Wraki przy drogach regionu (podróż drogą ma swoje znaleziska). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn")
	int32 RoadsideWreckCount = 14;

	/** Skały i ruiny przy punktach widokowych. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn")
	int32 ViewpointRockCount = 6;

	/** Kruki runiczne — Gdańsk albo regiony o wysokiej magii (MagicLevel >= 4). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn")
	int32 CrowCount = 3;

	/** Skały plażowe i klify wybrzeża wyspy (archipelag). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn|Coast")
	int32 CoastalRockCount = 26;

	/** Wraki statków przy brzegu i w zatokach. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn|Coast")
	int32 BeachWreckCount = 8;

	/** Skrzynie i beczki portowe przy portach wyspy. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn|Coast")
	int32 PortPropCount = 16;
};


/** Rodzaj drogi łączącej regiony ciągłego świata. */
UENUM(BlueprintType)
enum class EWorldRoadType : uint8
{
	Highway		UMETA(DisplayName = "Autostrada"),
	Regional	UMETA(DisplayName = "Droga regionalna"),
	Trail		UMETA(DisplayName = "Szlak")
};

/**
 * Droga między regionami — główny sposób podróży w ciągłym świecie
 * (pieszo lub pojazdem, bez ekranów ładowania). Waypoints prowadzą
 * z centrum miasta regionu A przez dzicz buforową do miasta regionu B.
 */
USTRUCT(BlueprintType)
struct FWorldRoad
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName Name = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ELastNeonRegion FromRegion = ELastNeonRegion::BielskoBiala;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ELastNeonRegion ToRegion = ELastNeonRegion::Krakow;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EWorldRoadType Type = EWorldRoadType::Regional;

	/** Punkty trasy w świecie (miasto A -> dzicz -> miasto B). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FVector> Waypoints;

	/** Długość trasy w cm (suma odcinków Waypoints). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float LengthCm = 0.0f;
};

/**
 * Trasa portalu NEON-a — rzadka, magiczna alternatywa dla podróży drogą.
 * Portal kosztuje energię i manę, ma cooldown, a NEON może go zamknąć
 * przy wydarzeniach świata (trzęsienie, burza neonowa).
 */
USTRUCT(BlueprintType)
struct FPortalRoute
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName Name = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ELastNeonRegion FromRegion = ELastNeonRegion::BielskoBiala;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ELastNeonRegion ToRegion = ELastNeonRegion::Warszawa;

	/** Pozycja portalu w regionie FromRegion. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FVector FromLocation = FVector::ZeroVector;

	/** Pozycja portalu w regionie ToRegion (cel podróży). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FVector ToLocation = FVector::ZeroVector;

	/** Koszt podróży portalem. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float EnergyCost = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float ManaCost = 20.0f;

	/** Cooldown portalu po podróży (sekundy). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float CooldownSeconds = 120.0f;
};

/** Sposób podróży w archipelagu. */
UENUM(BlueprintType)
enum class ETravelMode : uint8
{
	Land	UMETA(DisplayName = "Ląd (droga wyspy)"),
	Sea		UMETA(DisplayName = "Morze (statek/łódź)"),
	Bridge	UMETA(DisplayName = "Most"),
	Portal	UMETA(DisplayName = "Portal NEON-a"),
	Flight	UMETA(DisplayName = "Lot (kruki)")
};

/** Definicja wyspy archipelagu: regiony, granice lądu, wybrzeże i porty. */
USTRUCT(BlueprintType)
struct FIslandDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EIslandId Island = EIslandId::South;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Character;

	/** Granice lądu wyspy (suma regionów + pas wybrzeża); poza nimi jest morze. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FBox LandBounds = FBox(FVector(-75000.0f, -75000.0f, -5000.0f), FVector(75000.0f, 75000.0f, 30000.0f));

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FVector Center = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<ELastNeonRegion> Regions;

	/** Szerokość pasa plaży przy brzegu (cm) — generator stawia tam skały plażowe. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float BeachWidthCm = 12000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bHasCliffs = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 BayCount = 2;
};

/** Port wyspy: przystań statków, tablica ogłoszeń łowców, rynek portowy. */
USTRUCT(BlueprintType)
struct FSeaPort
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName Name = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ELastNeonRegion Region = ELastNeonRegion::Gdansk;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EIslandId Island = EIslandId::North;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FVector Location = FVector::ZeroVector;

	/** Port główny wyspy (statki dalekie); pomocniczy obsługuje trasy krótkie. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bMainPort = false;
};

/** Trasa morska między portami (statek portowy; łódź gracza jest wolniejsza). */
USTRUCT(BlueprintType)
struct FSeaRoute
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName Name = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName FromPort = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName ToPort = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ELastNeonRegion FromRegion = ELastNeonRegion::Gdansk;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ELastNeonRegion ToRegion = ELastNeonRegion::Warszawa;

	/** Punkty trasy na morzu (port -> otwarte morze -> port). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FVector> Waypoints;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float LengthCm = 0.0f;

	/** Czas podróży statkiem portowym (minuty gry). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float TravelMinutes = 30.0f;
};

/** Most między bliskimi wyspami (przejście piesze/pojazdem nad cieśniną). */
USTRUCT(BlueprintType)
struct FIslandBridge
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName Name = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ELastNeonRegion FromRegion = ELastNeonRegion::Poznan;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ELastNeonRegion ToRegion = ELastNeonRegion::Torun;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FVector FromLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FVector ToLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float TravelMinutes = 8.0f;
};

/** Jeden odcinek trasy podróży w archipelagu (wynik FindTravelRoute). */
USTRUCT(BlueprintType)
struct FTravelLeg
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ELastNeonRegion FromRegion = ELastNeonRegion::BielskoBiala;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ELastNeonRegion ToRegion = ELastNeonRegion::Warszawa;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ETravelMode Mode = ETravelMode::Land;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Label;

	/** Czas odcinka (sekundy gry). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float TravelSeconds = 0.0f;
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

	/** Wyspa regionu (archipelag Meta Universum). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EIslandId Island = EIslandId::South;

	/** Region nadmorski wyspy (plaże, klify, porty, latarnie). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bCoastal = true;

	/** Polska nazwa regionu do UI. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString DisplayName;

	/** Granice regionu (150000 x 150000 cm = 1,5 km). Przynależność punktu liczona w XY. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FBox Bounds = FBox(FVector(-75000.0f, -75000.0f, -5000.0f), FVector(75000.0f, 75000.0f, 30000.0f));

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
	 * Start (etap 4): Kraków 5, Warszawa 7, Gdańsk 3, Katowice 4,
	 * Rzeszów 2; pozostałe regiony 0 (Bielsko-Biała i Wrocław zawsze 0).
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
	case EWorldBiome::Plains:			return TEXT("Niziny");
	case EWorldBiome::Lakes:			return TEXT("Pojezierze");
	case EWorldBiome::IndustrialRuins:	return TEXT("Ruiny przemysłowe");
	case EWorldBiome::Highlands:		return TEXT("Wyżyny");
	case EWorldBiome::PrimevalForest:	return TEXT("Puszcza");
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
	case EPOIType::Town:			return TEXT("Miasteczko");
	case EPOIType::Village:			return TEXT("Wioska");
	case EPOIType::Viewpoint:		return TEXT("Punkt widokowy");
	case EPOIType::LakeShore:		return TEXT("Brzeg jeziora");
	case EPOIType::RiverCrossing:	return TEXT("Przeprawa rzeczna");
	case EPOIType::MountainPeak:	return TEXT("Szczyt górski");
	case EPOIType::Port:			return TEXT("Port");
	case EPOIType::BountyBoard:		return TEXT("Tablica ogłoszeń łowców");
	case EPOIType::GuildHideout:	return TEXT("Kryjówka gildii zabójców");
	case EPOIType::Lighthouse:		return TEXT("Latarnia morska");
	case EPOIType::Shipyard:		return TEXT("Stocznia");
	case EPOIType::SeaShrine:		return TEXT("Kapliczka morska");
	case EPOIType::Waterfall:		return TEXT("Wodospad");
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
	case ELastNeonRegion::Krakow:	return FName(TEXT("Krakow"));
	case ELastNeonRegion::Wroclaw:	return FName(TEXT("Wroclaw"));
	case ELastNeonRegion::Warszawa:	return FName(TEXT("Warszawa"));
	case ELastNeonRegion::Gdansk:	return FName(TEXT("Gdansk"));
	case ELastNeonRegion::Poznan:	return FName(TEXT("Poznan"));
	case ELastNeonRegion::Lodz:	return FName(TEXT("Lodz"));
	case ELastNeonRegion::Szczecin:	return FName(TEXT("Szczecin"));
	case ELastNeonRegion::Lublin:	return FName(TEXT("Lublin"));
	case ELastNeonRegion::Katowice:	return FName(TEXT("Katowice"));
	case ELastNeonRegion::Bialystok:	return FName(TEXT("Bialystok"));
	case ELastNeonRegion::Rzeszow:	return FName(TEXT("Rzeszow"));
	case ELastNeonRegion::Torun:	return FName(TEXT("Torun"));
	case ELastNeonRegion::Bydgoszcz:	return FName(TEXT("Bydgoszcz"));
	case ELastNeonRegion::Opole:	return FName(TEXT("Opole"));
	case ELastNeonRegion::Kielce:	return FName(TEXT("Kielce"));
	case ELastNeonRegion::Olsztyn:	return FName(TEXT("Olsztyn"));
	case ELastNeonRegion::GorzowWielkopolski:	return FName(TEXT("GorzowWielkopolski"));
	case ELastNeonRegion::ZielonaGora:	return FName(TEXT("ZielonaGora"));
	default:							return FName(TEXT("BielskoBiala"));
	}
}

/** Polska nazwa sposobu podróży w archipelagu. */
inline FString GetTravelModeDisplayName(ETravelMode Mode)
{
	switch (Mode)
	{
	case ETravelMode::Land:		return TEXT("Ląd (droga wyspy)");
	case ETravelMode::Sea:		return TEXT("Morze (statek/łódź)");
	case ETravelMode::Bridge:	return TEXT("Most");
	case ETravelMode::Portal:	return TEXT("Portal NEON-a");
	case ETravelMode::Flight:	return TEXT("Lot (kruki)");
	default:					return TEXT("Podróż");
	}
}
