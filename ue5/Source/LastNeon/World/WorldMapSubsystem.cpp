#include "World/WorldMapSubsystem.h"
#include "Math/NumericLimits.h"
#include "NeonWorldSubsystem.h"
#include "WeatherSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace
{
	/** Rozmiar regionu: 80000 cm = 800 m. */
	constexpr float RegionSize = 150000.0f; // 1,5 km; świat 5x5 regionów = 7,5 x 7,5 km, obwód 30 km = ok. 5 h pieszo przy 6 km/h
	constexpr float RegionHalfSize = RegionSize * 0.5f;

	/** Granice regionu wokół centrum (Z tylko poglądowe — przynależność liczymy w XY). */
	FBox MakeRegionBounds(const FVector& Center)
	{
		return FBox(
			Center + FVector(-RegionHalfSize, -RegionHalfSize, -5000.0f),
			Center + FVector(RegionHalfSize, RegionHalfSize, 30000.0f));
	}
}

void UWorldMapSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	BuildRegionDefinitions();

	// Śledzenie regionu gracza tylko w światach gry (nie w edytorze/preview).
	if (UWorld* World = GetWorld())
	{
		if (World->IsGameWorld())
		{
			World->GetTimerManager().SetTimer(RegionTrackingTimer, this, &UWorldMapSubsystem::UpdatePlayerRegion, 2.0f, true);
		}
	}
}

void UWorldMapSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RegionTrackingTimer);
	}
	Super::Deinitialize();
}

void UWorldMapSubsystem::BuildRegionDefinitions()
{
	RegionDefinitions.Reset();
	AllRegions.Reset();
	Roads.Reset();
	PortalRoutes.Reset();

	auto AddPOI = [](FRegionDefinition& Definition, const TCHAR* Name, const TCHAR* DisplayName,
		EPOIType Type, const FVector& Offset, bool bSeismicZoneOnly = false)
	{
		FWorldPOI POI;
		POI.Name = FName(Name);
		POI.DisplayName = DisplayName;
		POI.Type = Type;
		POI.Region = Definition.Region;
		POI.Location = Definition.Center + Offset;
		POI.bSeismicZoneOnly = bSeismicZoneOnly;
		Definition.POIs.Add(POI);
	};

	auto AddSpawn = [](FRegionDefinition& Definition, const FVector& Offset)
	{
		Definition.SpawnPoints.Add(Definition.Center + Offset);
	};

	auto MakeRegion = [this](ELastNeonRegion Region, EWorldBiome Biome, const FVector& Center,
		int32 Neon, int32 Magic, int32 Danger, int32 Vegetation, int32 Seismic)
	{
		FRegionDefinition Definition;
		Definition.Region = Region;
		Definition.Island = GetIslandForRegion(Region);
		Definition.bCoastal = Region != ELastNeonRegion::Katowice
			&& Region != ELastNeonRegion::Lodz && Region != ELastNeonRegion::Kielce;
		Definition.DisplayName = GetLastNeonRegionDisplayName(Region);
		Definition.Center = Center;
		Definition.Bounds = MakeRegionBounds(Center);
		Definition.Biome = Biome;
		Definition.BaseNeonLevel = Neon;
		Definition.BaseMagicLevel = Magic;
		Definition.BaseDanger = Danger;
		Definition.BaseVegetation = Vegetation;
		Definition.BaseSeismicActivity = Seismic;
		RegionDefinitions.Add(Region, Definition);
		AllRegions.Add(Region);
		return &RegionDefinitions[Region];
	};

	// Archipelag (decyzja Wiktora): 19 regionów na 7 wyspach rozdzielonych
	// morzem. Skala: świat 7,5 x 7,5 km; zwiedzenie archipelagu ok. 5 h.
	// Sejsmika startowa: Kraków 5, Warszawa 7, Gdańsk 3, Katowice 4,
	// Rzeszów 2; Bielsko-Biała i Wrocław zawsze bezpieczne (0).
	// Sąsiedztwa przelicza BuildSeaNetwork: wyspa + mosty (streaming per wyspa).

	// --- Bielsko-Biała: wiersz -2, kolumna -1; biom Mountains; sejsmika startowa 0 ---
	{
		FRegionDefinition* Definition = MakeRegion(ELastNeonRegion::BielskoBiala, EWorldBiome::Mountains,
			FVector(-300000.0f, 0.0f, 0.0f), 2, 2, 1, 3, 0);
		Definition->Neighbors = { ELastNeonRegion::Krakow, ELastNeonRegion::Katowice, ELastNeonRegion::Opole };
		Definition->SpawnSettings.RockCount = 90;
		Definition->SpawnSettings.TreeCount = 260;
		AddPOI(*Definition, TEXT("Camp_BielskoBiala"), TEXT("Obóz Ocalałych — Bielsko-Biała"), EPOIType::SurvivorCamp, FVector(-15000.0f, -20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Market_BielskoBiala"), TEXT("Rynek — Bielsko-Biała"), EPOIType::Market, FVector(-8000.0f, -12000.0f, 0.0f));
		AddPOI(*Definition, TEXT("City_BielskoBiala"), TEXT("Bielsko-Biała — centrum miasta"), EPOIType::Town, FVector(0.0f, 0.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Zywiec"), TEXT("Żywiec"), EPOIType::Town, FVector(-30000.0f, 25000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Cieszyn"), TEXT("Cieszyn"), EPOIType::Town, FVector(-45000.0f, -35000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Pszczyna"), TEXT("Pszczyna"), EPOIType::Town, FVector(35000.0f, -20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Village_BielskoBiala"), TEXT("Wioska — okolice Bielsko-Biała"), EPOIType::Village, FVector(-60000.0f, 55000.0f, 0.0f));
		AddPOI(*Definition, TEXT("NeonHouse_Bielsko"), TEXT("Dom NEON-a"), EPOIType::NeonHouse, FVector(45000.0f, 60000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Viewpoint_Szyndzielnia"), TEXT("Punkt widokowy — Szyndzielnia"), EPOIType::Viewpoint, FVector(60000.0f, -50000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Ruins_Bielsko"), TEXT("Ruiny Szyndzielni"), EPOIType::Ruins, FVector(55000.0f, -65000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Spawn_BielskoBiala"), TEXT("Punkt startowy — Bielsko-Biała"), EPOIType::SpawnPoint, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-19000.0f, -24000.0f, 0.0f));
	}

	// --- Kraków: wiersz -1, kolumna 0; biom RuinsCity; sejsmika startowa 5 ---
	{
		FRegionDefinition* Definition = MakeRegion(ELastNeonRegion::Krakow, EWorldBiome::RuinsCity,
			FVector(-150000.0f, 150000.0f, 0.0f), 3, 2, 3, 1, 5);
		Definition->Neighbors = { ELastNeonRegion::BielskoBiala, ELastNeonRegion::Lodz, ELastNeonRegion::Lublin, ELastNeonRegion::Katowice, ELastNeonRegion::Rzeszow, ELastNeonRegion::Kielce };
		Definition->SpawnSettings.RuinCount = 28;
		Definition->SpawnSettings.TownBuildingCount = 40;
		AddPOI(*Definition, TEXT("Camp_Krakow"), TEXT("Obóz Ocalałych — Kraków"), EPOIType::SurvivorCamp, FVector(-15000.0f, -20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Market_Krakow"), TEXT("Rynek — Kraków"), EPOIType::Market, FVector(-8000.0f, -12000.0f, 0.0f));
		AddPOI(*Definition, TEXT("City_Krakow"), TEXT("Kraków — centrum miasta"), EPOIType::Town, FVector(0.0f, 0.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Tarnow"), TEXT("Tarnów"), EPOIType::Town, FVector(55000.0f, 45000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_NowySacz"), TEXT("Nowy Sącz"), EPOIType::Town, FVector(-50000.0f, 55000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Zakopane"), TEXT("Zakopane"), EPOIType::Town, FVector(-75000.0f, -10000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Village_Krakow"), TEXT("Wioska — okolice Kraków"), EPOIType::Village, FVector(-46300.0f, 45900.0f, 0.0f));
		AddPOI(*Definition, TEXT("RuneCircle_Krakow"), TEXT("Krąg Runiczny Wawelu"), EPOIType::RuneCircle, FVector(30000.0f, 25000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Viewpoint_Kopiec"), TEXT("Punkt widokowy — Kopiec Kraka"), EPOIType::Viewpoint, FVector(-25000.0f, -40000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Anomaly_Krakow"), TEXT("Strefa Anomalii — Kazimierz"), EPOIType::AnomalyZone, FVector(15000.0f, -45000.0f, 0.0f));
		AddPOI(*Definition, TEXT("SeismicCrack_Krakow"), TEXT("Szczelina Runiczna — Podgórze"), EPOIType::AnomalyZone, FVector(50000.0f, -35000.0f, 0.0f), true);
		AddPOI(*Definition, TEXT("Spawn_Krakow"), TEXT("Punkt startowy — Kraków"), EPOIType::SpawnPoint, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-19000.0f, -24000.0f, 0.0f));
	}

	// --- Wrocław: wiersz 0, kolumna -2; biom RiverValley; sejsmika startowa 0 ---
	{
		FRegionDefinition* Definition = MakeRegion(ELastNeonRegion::Wroclaw, EWorldBiome::RiverValley,
			FVector(0.0f, -150000.0f, 0.0f), 2, 1, 2, 0, 0);
		Definition->Neighbors = { ELastNeonRegion::Poznan, ELastNeonRegion::Lodz, ELastNeonRegion::Katowice, ELastNeonRegion::Torun, ELastNeonRegion::Opole, ELastNeonRegion::GorzowWielkopolski, ELastNeonRegion::ZielonaGora };
		AddPOI(*Definition, TEXT("Camp_Wroclaw"), TEXT("Obóz Ocalałych — Wrocław"), EPOIType::SurvivorCamp, FVector(-15000.0f, -20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Market_Wroclaw"), TEXT("Rynek — Wrocław"), EPOIType::Market, FVector(-8000.0f, -12000.0f, 0.0f));
		AddPOI(*Definition, TEXT("City_Wroclaw"), TEXT("Wrocław — centrum miasta"), EPOIType::Town, FVector(0.0f, 0.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Legnica"), TEXT("Legnica"), EPOIType::Town, FVector(10000.0f, -55000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Walbrzych"), TEXT("Wałbrzych"), EPOIType::Town, FVector(-55000.0f, -25000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_JeleniaGora"), TEXT("Jelenia Góra"), EPOIType::Town, FVector(-65000.0f, -60000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Village_Wroclaw"), TEXT("Wioska — okolice Wrocław"), EPOIType::Village, FVector(-32600.0f, 36800.0f, 0.0f));
		AddPOI(*Definition, TEXT("Viewpoint_Wroclaw"), TEXT("Punkt widokowy — Wieża Sky Tower"), EPOIType::Viewpoint, FVector(20000.0f, 10000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Anomaly_Wroclaw"), TEXT("Anomalia Neonowa — Nadodrze"), EPOIType::AnomalyZone, FVector(-40000.0f, -30000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Ruins_Wroclaw"), TEXT("Ruiny Dzielnic Wrocławia"), EPOIType::Ruins, FVector(35000.0f, -30000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Spawn_Wroclaw"), TEXT("Punkt startowy — Wrocław"), EPOIType::SpawnPoint, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-19000.0f, -24000.0f, 0.0f));
	}

	// --- Warszawa: wiersz 2, kolumna 1; biom NeonWasteland; sejsmika startowa 7 ---
	{
		FRegionDefinition* Definition = MakeRegion(ELastNeonRegion::Warszawa, EWorldBiome::NeonWasteland,
			FVector(150000.0f, 150000.0f, 0.0f), 4, 3, 4, 1, 7);
		Definition->Neighbors = { ELastNeonRegion::Gdansk, ELastNeonRegion::Lodz, ELastNeonRegion::Lublin, ELastNeonRegion::Bialystok, ELastNeonRegion::Torun, ELastNeonRegion::Kielce, ELastNeonRegion::Olsztyn };
		Definition->SpawnSettings.TreeCount = 140;
		Definition->SpawnSettings.RuinCount = 34;
		Definition->SpawnSettings.WreckCount = 26;
		Definition->SpawnSettings.TownBuildingCount = 48;
		AddPOI(*Definition, TEXT("Camp_Warszawa"), TEXT("Obóz Ocalałych — Warszawa"), EPOIType::SurvivorCamp, FVector(-15000.0f, -20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Market_Warszawa"), TEXT("Rynek — Warszawa"), EPOIType::Market, FVector(-8000.0f, -12000.0f, 0.0f));
		AddPOI(*Definition, TEXT("City_Warszawa"), TEXT("Warszawa — centrum miasta"), EPOIType::Town, FVector(0.0f, 0.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Plock"), TEXT("Płock"), EPOIType::Town, FVector(45000.0f, -55000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Radom"), TEXT("Radom"), EPOIType::Town, FVector(-60000.0f, 15000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Siedlce"), TEXT("Siedlce"), EPOIType::Town, FVector(10000.0f, 60000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Ostroleka"), TEXT("Ostrołęka"), EPOIType::Town, FVector(65000.0f, 30000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Village_Warszawa"), TEXT("Wioska — okolice Warszawa"), EPOIType::Village, FVector(-58900.0f, 27700.0f, 0.0f));
		AddPOI(*Definition, TEXT("Viewpoint_Warszawa"), TEXT("Punkt widokowy — Ruiny PKiN"), EPOIType::Viewpoint, FVector(5000.0f, 8000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Anomaly_Warszawa"), TEXT("Strefa Anomalii — Centrum"), EPOIType::AnomalyZone, FVector(15000.0f, 12000.0f, 0.0f));
		AddPOI(*Definition, TEXT("SeismicCrack_Warszawa"), TEXT("Szczelina Runiczna — Praga"), EPOIType::AnomalyZone, FVector(55000.0f, -50000.0f, 0.0f), true);
		AddPOI(*Definition, TEXT("Ruins_Warszawa"), TEXT("Ruiny Śródmieścia"), EPOIType::Ruins, FVector(3000.0f, 40000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Spawn_Warszawa"), TEXT("Punkt startowy — Warszawa"), EPOIType::SpawnPoint, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-19000.0f, -24000.0f, 0.0f));
	}

	// --- Gdańsk: wiersz 4, kolumna 0; biom Coast; sejsmika startowa 3 ---
	{
		FRegionDefinition* Definition = MakeRegion(ELastNeonRegion::Gdansk, EWorldBiome::Coast,
			FVector(300000.0f, 0.0f, 0.0f), 3, 4, 3, 1, 3);
		Definition->Neighbors = { ELastNeonRegion::Warszawa, ELastNeonRegion::Poznan, ELastNeonRegion::Torun, ELastNeonRegion::Bydgoszcz, ELastNeonRegion::Olsztyn };
		Definition->SpawnSettings.RockCount = 50;
		Definition->SpawnSettings.CrowCount = 6;
		AddPOI(*Definition, TEXT("Camp_Gdansk"), TEXT("Obóz Ocalałych — Gdańsk"), EPOIType::SurvivorCamp, FVector(-15000.0f, -20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Market_Gdansk"), TEXT("Rynek — Gdańsk"), EPOIType::Market, FVector(-8000.0f, -12000.0f, 0.0f));
		AddPOI(*Definition, TEXT("City_Gdansk"), TEXT("Gdańsk — centrum miasta"), EPOIType::Town, FVector(0.0f, 0.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Gdynia"), TEXT("Gdynia"), EPOIType::Town, FVector(45000.0f, -25000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Slupsk"), TEXT("Słupsk"), EPOIType::Town, FVector(25000.0f, -75000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Tczew"), TEXT("Tczew"), EPOIType::Town, FVector(-45000.0f, 10000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Village_Gdansk"), TEXT("Wioska — okolice Gdańsk"), EPOIType::Village, FVector(-45200.0f, 48600.0f, 0.0f));
		AddPOI(*Definition, TEXT("RuneCircle_Gdansk"), TEXT("Krąg Runiczny Wybrzeża"), EPOIType::RuneCircle, FVector(40000.0f, 30000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Viewpoint_Zuraw"), TEXT("Punkt widokowy — Żuraw"), EPOIType::Viewpoint, FVector(-10000.0f, -5000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Ruins_Gdansk"), TEXT("Ruiny Stoczni"), EPOIType::Ruins, FVector(20000.0f, -40000.0f, 0.0f));
		AddPOI(*Definition, TEXT("SeismicCrack_Gdansk"), TEXT("Szczelina Runiczna — Żuraw"), EPOIType::AnomalyZone, FVector(-50000.0f, 40000.0f, 0.0f), true);
		AddPOI(*Definition, TEXT("Spawn_Gdansk"), TEXT("Punkt startowy — Gdańsk"), EPOIType::SpawnPoint, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-19000.0f, -24000.0f, 0.0f));
	}

	// --- Poznań: wiersz 2, kolumna -2; biom RiverValley; sejsmika startowa 0 ---
	{
		FRegionDefinition* Definition = MakeRegion(ELastNeonRegion::Poznan, EWorldBiome::RiverValley,
			FVector(150000.0f, -150000.0f, 0.0f), 3, 2, 3, 3, 0);
		Definition->Neighbors = { ELastNeonRegion::Wroclaw, ELastNeonRegion::Gdansk, ELastNeonRegion::Lodz, ELastNeonRegion::Szczecin, ELastNeonRegion::Torun, ELastNeonRegion::Bydgoszcz, ELastNeonRegion::GorzowWielkopolski, ELastNeonRegion::ZielonaGora };
		AddPOI(*Definition, TEXT("Camp_Poznan"), TEXT("Obóz Ocalałych — Poznań"), EPOIType::SurvivorCamp, FVector(-15000.0f, -20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Market_Poznan"), TEXT("Rynek — Poznań"), EPOIType::Market, FVector(-8000.0f, -12000.0f, 0.0f));
		AddPOI(*Definition, TEXT("City_Poznan"), TEXT("Poznań — centrum miasta"), EPOIType::Town, FVector(0.0f, 0.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Kalisz"), TEXT("Kalisz"), EPOIType::Town, FVector(-55000.0f, 40000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Konin"), TEXT("Konin"), EPOIType::Town, FVector(-10000.0f, 55000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Leszno"), TEXT("Leszno"), EPOIType::Town, FVector(-45000.0f, -35000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Gniezno"), TEXT("Gniezno"), EPOIType::Town, FVector(35000.0f, 25000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Village_Poznan"), TEXT("Wioska — okolice Poznań"), EPOIType::Village, FVector(-31500.0f, 39500.0f, 0.0f));
		AddPOI(*Definition, TEXT("Lake_Malta"), TEXT("Jezioro Maltańskie"), EPOIType::LakeShore, FVector(8000.0f, 15000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Viewpoint_Poznan"), TEXT("Punkt widokowy — Malta"), EPOIType::Viewpoint, FVector(12000.0f, 18000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Ruins_Poznan"), TEXT("Ruiny Starego Rynku"), EPOIType::Ruins, FVector(-5000.0f, -8000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Spawn_Poznan"), TEXT("Punkt startowy — Poznań"), EPOIType::SpawnPoint, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-19000.0f, -24000.0f, 0.0f));
	}

	// --- Łódź: wiersz 1, kolumna 0; biom IndustrialRuins; sejsmika startowa 0 ---
	{
		FRegionDefinition* Definition = MakeRegion(ELastNeonRegion::Lodz, EWorldBiome::IndustrialRuins,
			FVector(0.0f, 0.0f, 0.0f), 4, 2, 4, 0, 0);
		Definition->Neighbors = { ELastNeonRegion::Krakow, ELastNeonRegion::Wroclaw, ELastNeonRegion::Warszawa, ELastNeonRegion::Poznan, ELastNeonRegion::Katowice, ELastNeonRegion::Torun, ELastNeonRegion::Opole, ELastNeonRegion::Kielce };
		Definition->SpawnSettings.RuinCount = 26;
		Definition->SpawnSettings.WreckCount = 24;
		Definition->SpawnSettings.TownBuildingCount = 44;
		AddPOI(*Definition, TEXT("Camp_Lodz"), TEXT("Obóz Ocalałych — Łódź"), EPOIType::SurvivorCamp, FVector(-15000.0f, -20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Market_Lodz"), TEXT("Rynek — Łódź"), EPOIType::Market, FVector(-8000.0f, -12000.0f, 0.0f));
		AddPOI(*Definition, TEXT("City_Lodz"), TEXT("Łódź — centrum miasta"), EPOIType::Town, FVector(0.0f, 0.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Piotrkow"), TEXT("Piotrków Trybunalski"), EPOIType::Town, FVector(-40000.0f, 30000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Skierniewice"), TEXT("Skierniewice"), EPOIType::Town, FVector(30000.0f, 45000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Sieradz"), TEXT("Sieradz"), EPOIType::Town, FVector(-15000.0f, -50000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Village_Lodz"), TEXT("Wioska — okolice Łódź"), EPOIType::Village, FVector(-57800.0f, 30400.0f, 0.0f));
		AddPOI(*Definition, TEXT("Anomaly_Lodz"), TEXT("Anomalia Neonowa — Manufaktura"), EPOIType::AnomalyZone, FVector(10000.0f, -15000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Ruins_Lodz"), TEXT("Ruiny Fabryk Włókienniczych"), EPOIType::Ruins, FVector(-20000.0f, 10000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Spawn_Lodz"), TEXT("Punkt startowy — Łódź"), EPOIType::SpawnPoint, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-19000.0f, -24000.0f, 0.0f));
	}

	// --- Szczecin: wiersz 3, kolumna -3; biom Coast; sejsmika startowa 0 ---
	{
		FRegionDefinition* Definition = MakeRegion(ELastNeonRegion::Szczecin, EWorldBiome::Coast,
			FVector(300000.0f, -300000.0f, 0.0f), 3, 3, 3, 2, 0);
		Definition->Neighbors = { ELastNeonRegion::Poznan, ELastNeonRegion::Bydgoszcz, ELastNeonRegion::GorzowWielkopolski };
		Definition->SpawnSettings.RockCount = 50;
		Definition->SpawnSettings.CrowCount = 6;
		AddPOI(*Definition, TEXT("Camp_Szczecin"), TEXT("Obóz Ocalałych — Szczecin"), EPOIType::SurvivorCamp, FVector(-15000.0f, -20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Market_Szczecin"), TEXT("Rynek — Szczecin"), EPOIType::Market, FVector(-8000.0f, -12000.0f, 0.0f));
		AddPOI(*Definition, TEXT("City_Szczecin"), TEXT("Szczecin — centrum miasta"), EPOIType::Town, FVector(0.0f, 0.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Koszalin"), TEXT("Koszalin"), EPOIType::Town, FVector(45000.0f, 55000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Stargard"), TEXT("Stargard"), EPOIType::Town, FVector(-25000.0f, 35000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Swinoujscie"), TEXT("Świnoujście"), EPOIType::Town, FVector(65000.0f, -55000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Village_Szczecin"), TEXT("Wioska — okolice Szczecin"), EPOIType::Village, FVector(-44100.0f, 51300.0f, 0.0f));
		AddPOI(*Definition, TEXT("Lake_Dabie"), TEXT("Jezioro Dąbie"), EPOIType::LakeShore, FVector(15000.0f, 20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Viewpoint_Szczecin"), TEXT("Punkt widokowy — Wały Chrobrego"), EPOIType::Viewpoint, FVector(5000.0f, -5000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Ruins_Szczecin"), TEXT("Ruiny Portu Szczecińskiego"), EPOIType::Ruins, FVector(-15000.0f, -20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Spawn_Szczecin"), TEXT("Punkt startowy — Szczecin"), EPOIType::SpawnPoint, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-19000.0f, -24000.0f, 0.0f));
	}

	// --- Lublin: wiersz 1, kolumna 3; biom Plains; sejsmika startowa 0 ---
	{
		FRegionDefinition* Definition = MakeRegion(ELastNeonRegion::Lublin, EWorldBiome::Highlands,
			FVector(0.0f, 300000.0f, 0.0f), 2, 3, 2, 3, 0);
		Definition->Neighbors = { ELastNeonRegion::Krakow, ELastNeonRegion::Warszawa, ELastNeonRegion::Rzeszow, ELastNeonRegion::Kielce };
		Definition->SpawnSettings.TreeCount = 180;
		AddPOI(*Definition, TEXT("Camp_Lublin"), TEXT("Obóz Ocalałych — Lublin"), EPOIType::SurvivorCamp, FVector(-15000.0f, -20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Market_Lublin"), TEXT("Rynek — Lublin"), EPOIType::Market, FVector(-8000.0f, -12000.0f, 0.0f));
		AddPOI(*Definition, TEXT("City_Lublin"), TEXT("Lublin — centrum miasta"), EPOIType::Town, FVector(0.0f, 0.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Zamosc"), TEXT("Zamość"), EPOIType::Town, FVector(-55000.0f, 25000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Chelm"), TEXT("Chełm"), EPOIType::Town, FVector(-10000.0f, 55000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_BialaPodlaska"), TEXT("Biała Podlaska"), EPOIType::Town, FVector(55000.0f, 20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Village_Lublin"), TEXT("Wioska — okolice Lublin"), EPOIType::Village, FVector(-30400.0f, 42200.0f, 0.0f));
		AddPOI(*Definition, TEXT("RuneCircle_Lublin"), TEXT("Krąg Runiczny Lubelszczyzny"), EPOIType::RuneCircle, FVector(20000.0f, -25000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Ruins_Lublin"), TEXT("Ruiny Zamku Lubelskiego"), EPOIType::Ruins, FVector(-8000.0f, 5000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Spawn_Lublin"), TEXT("Punkt startowy — Lublin"), EPOIType::SpawnPoint, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-19000.0f, -24000.0f, 0.0f));
	}

	// --- Katowice: wiersz -1, kolumna -1; biom IndustrialRuins; sejsmika startowa 4 ---
	{
		FRegionDefinition* Definition = MakeRegion(ELastNeonRegion::Katowice, EWorldBiome::IndustrialRuins,
			FVector(-150000.0f, 0.0f, 0.0f), 4, 1, 4, 0, 4);
		Definition->Neighbors = { ELastNeonRegion::BielskoBiala, ELastNeonRegion::Krakow, ELastNeonRegion::Wroclaw, ELastNeonRegion::Lodz, ELastNeonRegion::Opole, ELastNeonRegion::Kielce };
		Definition->SpawnSettings.RuinCount = 26;
		Definition->SpawnSettings.WreckCount = 24;
		Definition->SpawnSettings.TownBuildingCount = 44;
		AddPOI(*Definition, TEXT("Camp_Katowice"), TEXT("Obóz Ocalałych — Katowice"), EPOIType::SurvivorCamp, FVector(-15000.0f, -20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Market_Katowice"), TEXT("Rynek — Katowice"), EPOIType::Market, FVector(-8000.0f, -12000.0f, 0.0f));
		AddPOI(*Definition, TEXT("City_Katowice"), TEXT("Katowice — centrum miasta"), EPOIType::Town, FVector(0.0f, 0.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Gliwice"), TEXT("Gliwice"), EPOIType::Town, FVector(15000.0f, -45000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Zabrze"), TEXT("Zabrze"), EPOIType::Town, FVector(8000.0f, -25000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Bytom"), TEXT("Bytom"), EPOIType::Town, FVector(25000.0f, -15000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Rybnik"), TEXT("Rybnik"), EPOIType::Town, FVector(-30000.0f, -35000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Czestochowa"), TEXT("Częstochowa"), EPOIType::Town, FVector(65000.0f, 10000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Sosnowiec"), TEXT("Sosnowiec"), EPOIType::Town, FVector(20000.0f, 25000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Village_Katowice"), TEXT("Wioska — okolice Katowice"), EPOIType::Village, FVector(-56700.0f, 33100.0f, 0.0f));
		AddPOI(*Definition, TEXT("Anomaly_Katowice"), TEXT("Anomalia Neonowa — Huta"), EPOIType::AnomalyZone, FVector(-10000.0f, 15000.0f, 0.0f));
		AddPOI(*Definition, TEXT("SeismicCrack_Katowice"), TEXT("Szczelina Runiczna — Szkody Górnicze"), EPOIType::AnomalyZone, FVector(-35000.0f, 30000.0f, 0.0f), true);
		AddPOI(*Definition, TEXT("Ruins_Katowice"), TEXT("Ruiny Kopalni"), EPOIType::Ruins, FVector(-20000.0f, -10000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Spawn_Katowice"), TEXT("Punkt startowy — Katowice"), EPOIType::SpawnPoint, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-19000.0f, -24000.0f, 0.0f));
	}

	// --- Białystok: wiersz 3, kolumna 3; biom Forest; sejsmika startowa 0 ---
	{
		FRegionDefinition* Definition = MakeRegion(ELastNeonRegion::Bialystok, EWorldBiome::PrimevalForest,
			FVector(300000.0f, 300000.0f, 0.0f), 1, 3, 2, 5, 0);
		Definition->Neighbors = { ELastNeonRegion::Warszawa, ELastNeonRegion::Olsztyn };
		Definition->SpawnSettings.TreeCount = 320;
		AddPOI(*Definition, TEXT("Camp_Bialystok"), TEXT("Obóz Ocalałych — Białystok"), EPOIType::SurvivorCamp, FVector(-15000.0f, -20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Market_Bialystok"), TEXT("Rynek — Białystok"), EPOIType::Market, FVector(-8000.0f, -12000.0f, 0.0f));
		AddPOI(*Definition, TEXT("City_Bialystok"), TEXT("Białystok — centrum miasta"), EPOIType::Town, FVector(0.0f, 0.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Suwalki"), TEXT("Suwałki"), EPOIType::Town, FVector(65000.0f, 15000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Lomza"), TEXT("Łomża"), EPOIType::Town, FVector(15000.0f, -45000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Village_Bialystok"), TEXT("Wioska — okolice Białystok"), EPOIType::Village, FVector(-43000.0f, 54000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Lake_Wigry"), TEXT("Jezioro Wigry"), EPOIType::LakeShore, FVector(55000.0f, 25000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Viewpoint_Bialystok"), TEXT("Punkt widokowy — Puszcza Białowieska"), EPOIType::Viewpoint, FVector(-40000.0f, 30000.0f, 0.0f));
		AddPOI(*Definition, TEXT("RuneCircle_Bialystok"), TEXT("Krąg Runiczny Puszczy"), EPOIType::RuneCircle, FVector(-30000.0f, 20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Spawn_Bialystok"), TEXT("Punkt startowy — Białystok"), EPOIType::SpawnPoint, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-19000.0f, -24000.0f, 0.0f));
	}

	// --- Rzeszów: wiersz -1, kolumna 2; biom Mountains; sejsmika startowa 2 ---
	{
		FRegionDefinition* Definition = MakeRegion(ELastNeonRegion::Rzeszow, EWorldBiome::Mountains,
			FVector(-150000.0f, 300000.0f, 0.0f), 2, 2, 2, 3, 2);
		Definition->Neighbors = { ELastNeonRegion::Krakow, ELastNeonRegion::Lublin, ELastNeonRegion::Kielce };
		Definition->SpawnSettings.RockCount = 90;
		Definition->SpawnSettings.TreeCount = 260;
		AddPOI(*Definition, TEXT("Camp_Rzeszow"), TEXT("Obóz Ocalałych — Rzeszów"), EPOIType::SurvivorCamp, FVector(-15000.0f, -20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Market_Rzeszow"), TEXT("Rynek — Rzeszów"), EPOIType::Market, FVector(-8000.0f, -12000.0f, 0.0f));
		AddPOI(*Definition, TEXT("City_Rzeszow"), TEXT("Rzeszów — centrum miasta"), EPOIType::Town, FVector(0.0f, 0.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Przemysl"), TEXT("Przemyśl"), EPOIType::Town, FVector(5000.0f, 60000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Krosno"), TEXT("Krosno"), EPOIType::Town, FVector(-35000.0f, -10000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Tarnobrzeg"), TEXT("Tarnobrzeg"), EPOIType::Town, FVector(45000.0f, -25000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Village_Rzeszow"), TEXT("Wioska — okolice Rzeszów"), EPOIType::Village, FVector(-29300.0f, 44900.0f, 0.0f));
		AddPOI(*Definition, TEXT("Viewpoint_Bieszczady"), TEXT("Punkt widokowy — Bieszczady"), EPOIType::Viewpoint, FVector(-60000.0f, 45000.0f, 0.0f));
		AddPOI(*Definition, TEXT("SeismicCrack_Rzeszow"), TEXT("Szczelina Runiczna — Pogórze"), EPOIType::AnomalyZone, FVector(-45000.0f, 20000.0f, 0.0f), true);
		AddPOI(*Definition, TEXT("Ruins_Rzeszow"), TEXT("Ruiny Zamku w Łańcucie"), EPOIType::Ruins, FVector(15000.0f, 20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Spawn_Rzeszow"), TEXT("Punkt startowy — Rzeszów"), EPOIType::SpawnPoint, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-19000.0f, -24000.0f, 0.0f));
	}

	// --- Toruń: wiersz 3, kolumna 0; biom RiverValley; sejsmika startowa 0 ---
	{
		FRegionDefinition* Definition = MakeRegion(ELastNeonRegion::Torun, EWorldBiome::RiverValley,
			FVector(150000.0f, 0.0f, 0.0f), 2, 3, 2, 2, 0);
		Definition->Neighbors = { ELastNeonRegion::Wroclaw, ELastNeonRegion::Warszawa, ELastNeonRegion::Gdansk, ELastNeonRegion::Poznan, ELastNeonRegion::Lodz, ELastNeonRegion::Bydgoszcz, ELastNeonRegion::Kielce, ELastNeonRegion::Olsztyn };
		AddPOI(*Definition, TEXT("Camp_Torun"), TEXT("Obóz Ocalałych — Toruń"), EPOIType::SurvivorCamp, FVector(-15000.0f, -20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Market_Torun"), TEXT("Rynek — Toruń"), EPOIType::Market, FVector(-8000.0f, -12000.0f, 0.0f));
		AddPOI(*Definition, TEXT("City_Torun"), TEXT("Toruń — centrum miasta"), EPOIType::Town, FVector(0.0f, 0.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Wloclawek"), TEXT("Włocławek"), EPOIType::Town, FVector(-35000.0f, 35000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Grudziadz"), TEXT("Grudziądz"), EPOIType::Town, FVector(45000.0f, -10000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Village_Torun"), TEXT("Wioska — okolice Toruń"), EPOIType::Village, FVector(-55600.0f, 35800.0f, 0.0f));
		AddPOI(*Definition, TEXT("RuneCircle_Torun"), TEXT("Krąg Runiczny Astronomów"), EPOIType::RuneCircle, FVector(10000.0f, 10000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Viewpoint_Torun"), TEXT("Punkt widokowy — Bulwar Wiślany"), EPOIType::Viewpoint, FVector(-5000.0f, -12000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Spawn_Torun"), TEXT("Punkt startowy — Toruń"), EPOIType::SpawnPoint, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-19000.0f, -24000.0f, 0.0f));
	}

	// --- Bydgoszcz: wiersz 3, kolumna -1; biom Forest; sejsmika startowa 0 ---
	{
		FRegionDefinition* Definition = MakeRegion(ELastNeonRegion::Bydgoszcz, EWorldBiome::Forest,
			FVector(300000.0f, -150000.0f, 0.0f), 3, 2, 3, 2, 0);
		Definition->Neighbors = { ELastNeonRegion::Gdansk, ELastNeonRegion::Poznan, ELastNeonRegion::Szczecin, ELastNeonRegion::Torun, ELastNeonRegion::GorzowWielkopolski };
		Definition->SpawnSettings.TreeCount = 320;
		AddPOI(*Definition, TEXT("Camp_Bydgoszcz"), TEXT("Obóz Ocalałych — Bydgoszcz"), EPOIType::SurvivorCamp, FVector(-15000.0f, -20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Market_Bydgoszcz"), TEXT("Rynek — Bydgoszcz"), EPOIType::Market, FVector(-8000.0f, -12000.0f, 0.0f));
		AddPOI(*Definition, TEXT("City_Bydgoszcz"), TEXT("Bydgoszcz — centrum miasta"), EPOIType::Town, FVector(0.0f, 0.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Inowroclaw"), TEXT("Inowrocław"), EPOIType::Town, FVector(-40000.0f, 20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Pila"), TEXT("Piła"), EPOIType::Town, FVector(20000.0f, -60000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Village_Bydgoszcz"), TEXT("Wioska — okolice Bydgoszcz"), EPOIType::Village, FVector(-41900.0f, 26700.0f, 0.0f));
		AddPOI(*Definition, TEXT("Ruins_Bydgoszcz"), TEXT("Ruiny Spichrzy nad Brdą"), EPOIType::Ruins, FVector(5000.0f, -5000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Lake_Bydgoszcz"), TEXT("Jezioro Borówno"), EPOIType::LakeShore, FVector(30000.0f, 15000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Spawn_Bydgoszcz"), TEXT("Punkt startowy — Bydgoszcz"), EPOIType::SpawnPoint, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-19000.0f, -24000.0f, 0.0f));
	}

	// --- Opole: wiersz 0, kolumna -1; biom Plains; sejsmika startowa 0 ---
	{
		FRegionDefinition* Definition = MakeRegion(ELastNeonRegion::Opole, EWorldBiome::Plains,
			FVector(-150000.0f, -150000.0f, 0.0f), 2, 1, 2, 2, 0);
		Definition->Neighbors = { ELastNeonRegion::BielskoBiala, ELastNeonRegion::Wroclaw, ELastNeonRegion::Lodz, ELastNeonRegion::Katowice, ELastNeonRegion::ZielonaGora };
		Definition->SpawnSettings.TreeCount = 180;
		AddPOI(*Definition, TEXT("Camp_Opole"), TEXT("Obóz Ocalałych — Opole"), EPOIType::SurvivorCamp, FVector(-15000.0f, -20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Market_Opole"), TEXT("Rynek — Opole"), EPOIType::Market, FVector(-8000.0f, -12000.0f, 0.0f));
		AddPOI(*Definition, TEXT("City_Opole"), TEXT("Opole — centrum miasta"), EPOIType::Town, FVector(0.0f, 0.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Nysa"), TEXT("Nysa"), EPOIType::Town, FVector(-35000.0f, -30000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Kedzierzyn"), TEXT("Kędzierzyn-Koźle"), EPOIType::Town, FVector(-20000.0f, 35000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Village_Opole"), TEXT("Wioska — okolice Opole"), EPOIType::Village, FVector(-28200.0f, 47600.0f, 0.0f));
		AddPOI(*Definition, TEXT("Ruins_Opole"), TEXT("Ruiny Wieży Piastowskiej"), EPOIType::Ruins, FVector(5000.0f, 5000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Spawn_Opole"), TEXT("Punkt startowy — Opole"), EPOIType::SpawnPoint, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-19000.0f, -24000.0f, 0.0f));
	}

	// --- Kielce: wiersz 0, kolumna 1; biom Mountains; sejsmika startowa 0 ---
	{
		FRegionDefinition* Definition = MakeRegion(ELastNeonRegion::Kielce, EWorldBiome::Highlands,
			FVector(0.0f, 150000.0f, 0.0f), 2, 3, 3, 3, 0);
		Definition->Neighbors = { ELastNeonRegion::Krakow, ELastNeonRegion::Warszawa, ELastNeonRegion::Lodz, ELastNeonRegion::Lublin, ELastNeonRegion::Katowice, ELastNeonRegion::Rzeszow, ELastNeonRegion::Torun };
		Definition->SpawnSettings.RockCount = 90;
		Definition->SpawnSettings.TreeCount = 260;
		AddPOI(*Definition, TEXT("Camp_Kielce"), TEXT("Obóz Ocalałych — Kielce"), EPOIType::SurvivorCamp, FVector(-15000.0f, -20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Market_Kielce"), TEXT("Rynek — Kielce"), EPOIType::Market, FVector(-8000.0f, -12000.0f, 0.0f));
		AddPOI(*Definition, TEXT("City_Kielce"), TEXT("Kielce — centrum miasta"), EPOIType::Town, FVector(0.0f, 0.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Sandomierz"), TEXT("Sandomierz"), EPOIType::Town, FVector(-15000.0f, 60000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Ostrowiec"), TEXT("Ostrowiec Świętokrzyski"), EPOIType::Town, FVector(30000.0f, 25000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Starachowice"), TEXT("Starachowice"), EPOIType::Town, FVector(35000.0f, -10000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Village_Kielce"), TEXT("Wioska — okolice Kielce"), EPOIType::Village, FVector(-54500.0f, 38500.0f, 0.0f));
		AddPOI(*Definition, TEXT("Viewpoint_Lysica"), TEXT("Punkt widokowy — Łysica"), EPOIType::Viewpoint, FVector(25000.0f, -5000.0f, 0.0f));
		AddPOI(*Definition, TEXT("RuneCircle_Kielce"), TEXT("Krąg Runiczny Świętokrzyski"), EPOIType::RuneCircle, FVector(20000.0f, 0.0f, 0.0f));
		AddPOI(*Definition, TEXT("Spawn_Kielce"), TEXT("Punkt startowy — Kielce"), EPOIType::SpawnPoint, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-19000.0f, -24000.0f, 0.0f));
	}

	// --- Olsztyn: wiersz 4, kolumna 2; biom Lakes; sejsmika startowa 0 ---
	{
		FRegionDefinition* Definition = MakeRegion(ELastNeonRegion::Olsztyn, EWorldBiome::Lakes,
			FVector(300000.0f, 150000.0f, 0.0f), 2, 4, 2, 4, 0);
		Definition->Neighbors = { ELastNeonRegion::Warszawa, ELastNeonRegion::Gdansk, ELastNeonRegion::Bialystok, ELastNeonRegion::Torun };
		Definition->SpawnSettings.TreeCount = 280;
		Definition->SpawnSettings.FireflyCount = 20;
		AddPOI(*Definition, TEXT("Camp_Olsztyn"), TEXT("Obóz Ocalałych — Olsztyn"), EPOIType::SurvivorCamp, FVector(-15000.0f, -20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Market_Olsztyn"), TEXT("Rynek — Olsztyn"), EPOIType::Market, FVector(-8000.0f, -12000.0f, 0.0f));
		AddPOI(*Definition, TEXT("City_Olsztyn"), TEXT("Olsztyn — centrum miasta"), EPOIType::Town, FVector(0.0f, 0.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Elblag"), TEXT("Elbląg"), EPOIType::Town, FVector(45000.0f, -45000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Elk"), TEXT("Ełk"), EPOIType::Town, FVector(5000.0f, 60000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Gizycko"), TEXT("Giżycko"), EPOIType::Town, FVector(30000.0f, 35000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Village_Olsztyn"), TEXT("Wioska — okolice Olsztyn"), EPOIType::Village, FVector(-40800.0f, 29400.0f, 0.0f));
		AddPOI(*Definition, TEXT("Lake_Ukiel"), TEXT("Jezioro Ukiel"), EPOIType::LakeShore, FVector(-8000.0f, -10000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Viewpoint_Olsztyn"), TEXT("Punkt widokowy — Mazury"), EPOIType::Viewpoint, FVector(25000.0f, 30000.0f, 0.0f));
		AddPOI(*Definition, TEXT("RuneCircle_Olsztyn"), TEXT("Krąg Runiczny Mazur"), EPOIType::RuneCircle, FVector(15000.0f, 20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Spawn_Olsztyn"), TEXT("Punkt startowy — Olsztyn"), EPOIType::SpawnPoint, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-19000.0f, -24000.0f, 0.0f));
	}

	// --- Gorzów Wielkopolski: wiersz 2, kolumna -3; biom Forest; sejsmika startowa 0 ---
	{
		FRegionDefinition* Definition = MakeRegion(ELastNeonRegion::GorzowWielkopolski, EWorldBiome::Forest,
			FVector(150000.0f, -300000.0f, 0.0f), 2, 2, 2, 3, 0);
		Definition->Neighbors = { ELastNeonRegion::Wroclaw, ELastNeonRegion::Poznan, ELastNeonRegion::Szczecin, ELastNeonRegion::Bydgoszcz, ELastNeonRegion::ZielonaGora };
		Definition->SpawnSettings.TreeCount = 320;
		AddPOI(*Definition, TEXT("Camp_GorzowWielkopolski"), TEXT("Obóz Ocalałych — Gorzów Wielkopolski"), EPOIType::SurvivorCamp, FVector(-15000.0f, -20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Market_GorzowWielkopolski"), TEXT("Rynek — Gorzów Wielkopolski"), EPOIType::Market, FVector(-8000.0f, -12000.0f, 0.0f));
		AddPOI(*Definition, TEXT("City_GorzowWielkopolski"), TEXT("Gorzów Wielkopolski — centrum miasta"), EPOIType::Town, FVector(0.0f, 0.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Zary"), TEXT("Żary"), EPOIType::Town, FVector(-60000.0f, 10000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Village_GorzowWielkopolski"), TEXT("Wioska — okolice Gorzów Wielkopolski"), EPOIType::Village, FVector(-27100.0f, 50300.0f, 0.0f));
		AddPOI(*Definition, TEXT("Lake_Gorzow"), TEXT("Jezioro Lubie"), EPOIType::LakeShore, FVector(20000.0f, 20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Ruins_Gorzow"), TEXT("Ruiny Katedry Gorzowskiej"), EPOIType::Ruins, FVector(0.0f, 5000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Spawn_GorzowWielkopolski"), TEXT("Punkt startowy — Gorzów Wielkopolski"), EPOIType::SpawnPoint, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-19000.0f, -24000.0f, 0.0f));
	}

	// --- Zielona Góra: wiersz 1, kolumna -3; biom Forest; sejsmika startowa 0 ---
	{
		FRegionDefinition* Definition = MakeRegion(ELastNeonRegion::ZielonaGora, EWorldBiome::Forest,
			FVector(0.0f, -300000.0f, 0.0f), 2, 2, 2, 4, 0);
		Definition->Neighbors = { ELastNeonRegion::Wroclaw, ELastNeonRegion::Poznan, ELastNeonRegion::Opole, ELastNeonRegion::GorzowWielkopolski };
		Definition->SpawnSettings.TreeCount = 320;
		AddPOI(*Definition, TEXT("Camp_ZielonaGora"), TEXT("Obóz Ocalałych — Zielona Góra"), EPOIType::SurvivorCamp, FVector(-15000.0f, -20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Market_ZielonaGora"), TEXT("Rynek — Zielona Góra"), EPOIType::Market, FVector(-8000.0f, -12000.0f, 0.0f));
		AddPOI(*Definition, TEXT("City_ZielonaGora"), TEXT("Zielona Góra — centrum miasta"), EPOIType::Town, FVector(0.0f, 0.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_NowaSol"), TEXT("Nowa Sól"), EPOIType::Town, FVector(-25000.0f, 15000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Town_Zagan"), TEXT("Żagań"), EPOIType::Town, FVector(-40000.0f, -20000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Village_ZielonaGora"), TEXT("Wioska — okolice Zielona Góra"), EPOIType::Village, FVector(-53400.0f, 41200.0f, 0.0f));
		AddPOI(*Definition, TEXT("Viewpoint_ZielonaGora"), TEXT("Punkt widokowy — Wzgórza Winiarskie"), EPOIType::Viewpoint, FVector(8000.0f, 8000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Ruins_ZielonaGora"), TEXT("Ruiny Wieży Braniborskiej"), EPOIType::Ruins, FVector(-5000.0f, -5000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Spawn_ZielonaGora"), TEXT("Punkt startowy — Zielona Góra"), EPOIType::SpawnPoint, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-12000.0f, -17000.0f, 0.0f));
		AddSpawn(*Definition, FVector(-19000.0f, -24000.0f, 0.0f));
	}


	// Tereny Polski: rzeki (Wisła, Odra, Warta), szczyty i Puszcza Białowieska.
	{
		auto AddTerrainPOI = [&AddPOI, this](ELastNeonRegion Region, const TCHAR* Name, const TCHAR* DisplayName,
			EPOIType Type, const FVector& Offset)
		{
			if (FRegionDefinition* Definition = RegionDefinitions.Find(Region))
			{
				AddPOI(*Definition, Name, DisplayName, Type, Offset);
			}
		};
		// Wisła: przeprawy i mosty od Krakowa po Gdańsk.
		AddTerrainPOI(ELastNeonRegion::Krakow, TEXT("River_Wisla_Krakow"), TEXT("Most na Wiśle — Kraków"), EPOIType::RiverCrossing, FVector(-12000.0f, -20000.0f, 0.0f));
		AddTerrainPOI(ELastNeonRegion::Warszawa, TEXT("River_Wisla_Warszawa"), TEXT("Most Poniatowskiego — Wisła"), EPOIType::RiverCrossing, FVector(-5000.0f, 18000.0f, 0.0f));
		AddTerrainPOI(ELastNeonRegion::Torun, TEXT("River_Wisla_Torun"), TEXT("Most na Wiśle — Toruń"), EPOIType::RiverCrossing, FVector(-8000.0f, -8000.0f, 0.0f));
		AddTerrainPOI(ELastNeonRegion::Gdansk, TEXT("River_Wisla_Gdansk"), TEXT("Ujście Wisły"), EPOIType::RiverCrossing, FVector(-25000.0f, 25000.0f, 0.0f));
		// Odra: Wrocław i Szczecin.
		AddTerrainPOI(ELastNeonRegion::Wroclaw, TEXT("River_Odra_Wroclaw"), TEXT("Mosty na Odrze — Wrocław"), EPOIType::RiverCrossing, FVector(0.0f, 0.0f, 0.0f));
		AddTerrainPOI(ELastNeonRegion::Szczecin, TEXT("River_Odra_Szczecin"), TEXT("Przeprawa przez Odrę — Szczecin"), EPOIType::RiverCrossing, FVector(0.0f, -10000.0f, 0.0f));
		// Warta: Poznań i Gorzów.
		AddTerrainPOI(ELastNeonRegion::Poznan, TEXT("River_Warta_Poznan"), TEXT("Most na Warcie — Poznań"), EPOIType::RiverCrossing, FVector(-3000.0f, 5000.0f, 0.0f));
		AddTerrainPOI(ELastNeonRegion::GorzowWielkopolski, TEXT("River_Warta_Gorzow"), TEXT("Przeprawa przez Wartę — Gorzów"), EPOIType::RiverCrossing, FVector(-5000.0f, 0.0f, 0.0f));
		// Góry południa: Beskidy i Tatry, Bieszczady.
		AddTerrainPOI(ELastNeonRegion::BielskoBiala, TEXT("Peak_Rysy"), TEXT("Rysy — szczyt Tatr"), EPOIType::MountainPeak, FVector(-60000.0f, 30000.0f, 0.0f));
		AddTerrainPOI(ELastNeonRegion::BielskoBiala, TEXT("Peak_BabiaGora"), TEXT("Babia Góra — Beskidy"), EPOIType::MountainPeak, FVector(-45000.0f, 45000.0f, 0.0f));
		AddTerrainPOI(ELastNeonRegion::Rzeszow, TEXT("Peak_Tarnica"), TEXT("Tarnica — Bieszczady"), EPOIType::MountainPeak, FVector(-55000.0f, 40000.0f, 0.0f));
		// Puszcza Białowieska: prastary las z wyjątkowymi stworzeniami.
		AddTerrainPOI(ELastNeonRegion::Bialystok, TEXT("Primeval_Bialowieza"), TEXT("Puszcza Białowieska"), EPOIType::AnomalyZone, FVector(-35000.0f, 25000.0f, 0.0f));
	}

	// Portale NEON-a (rzadka, magiczna alternatywa dla dróg) — POI w regionach końcowych.
	{
		auto AddPortalPOI = [&AddPOI, this](ELastNeonRegion Region, const TCHAR* Name, const TCHAR* DisplayName, const FVector& Offset)
		{
			if (FRegionDefinition* Definition = RegionDefinitions.Find(Region))
			{
				AddPOI(*Definition, Name, DisplayName, EPOIType::Portal, Offset);
			}
		};
		AddPortalPOI(ELastNeonRegion::BielskoBiala, TEXT("Portal_Bielsko_Warszawa_From"), TEXT("Portal Beskidzki"), FVector(-40000.0f, 45000.0f, 0.0f));
		AddPortalPOI(ELastNeonRegion::Warszawa, TEXT("Portal_Bielsko_Warszawa_To"), TEXT("Portal Warszawski"), FVector(40000.0f, 40000.0f, 0.0f));
		AddPortalPOI(ELastNeonRegion::Gdansk, TEXT("Portal_Gdansk_Krakow_From"), TEXT("Portal Bałtycki"), FVector(-30000.0f, -30000.0f, 0.0f));
		AddPortalPOI(ELastNeonRegion::Krakow, TEXT("Portal_Gdansk_Krakow_To"), TEXT("Portal Wawelski"), FVector(25000.0f, -25000.0f, 0.0f));
		AddPortalPOI(ELastNeonRegion::Poznan, TEXT("Portal_Poznan_Lublin_From"), TEXT("Portal Wielkopolski"), FVector(30000.0f, -30000.0f, 0.0f));
		AddPortalPOI(ELastNeonRegion::Lublin, TEXT("Portal_Poznan_Lublin_To"), TEXT("Portal Lubelski"), FVector(-30000.0f, -30000.0f, 0.0f));
		AddPortalPOI(ELastNeonRegion::Szczecin, TEXT("Portal_Szczecin_Olsztyn_From"), TEXT("Portal Pomorski"), FVector(-20000.0f, 30000.0f, 0.0f));
		AddPortalPOI(ELastNeonRegion::Olsztyn, TEXT("Portal_Szczecin_Olsztyn_To"), TEXT("Portal Mazurski"), FVector(-25000.0f, -25000.0f, 0.0f));
	}

	BuildRoadNetwork();
	BuildPortalNetwork();
	BuildSeaNetwork();
}

void UWorldMapSubsystem::BuildRoadNetwork()
{
	Roads.Reset();

	auto AddRoad = [this](ELastNeonRegion From, ELastNeonRegion To, EWorldRoadType Type, const TCHAR* DisplayName)
	{
		const FRegionDefinition* FromDef = RegionDefinitions.Find(From);
		const FRegionDefinition* ToDef = RegionDefinitions.Find(To);
		if (!FromDef || !ToDef)
		{
			return;
		}
		// Archipelag: drogi istnieją tylko wewnątrz wyspy. Połączenia
		// między wyspami to trasy morskie, mosty albo portale NEON-a.
		if (FromDef->Island != ToDef->Island)
		{
			return;
		}
		FWorldRoad Road;
		Road.Name = FName(*FString::Printf(TEXT("Road_%s_%s"),
			*GetLastNeonRegionTagName(From).ToString(), *GetLastNeonRegionTagName(To).ToString()));
		Road.DisplayName = DisplayName;
		Road.FromRegion = From;
		Road.ToRegion = To;
		Road.Type = Type;
		// Trasa: miasto A -> dzicz buforowa (punkt środkowy odsunięty
		// prostopadle, deterministycznie) -> miasto B. Droga jest ciągła:
		// gracz jedzie nią bez ekranu ładowania (World Partition).
		const FVector A = FromDef->Center;
		const FVector B = ToDef->Center;
		const FVector Direction = (B - A).GetSafeNormal2D();
		const FVector Perpendicular(-Direction.Y, Direction.X, 0.0f);
		const float Bend = (static_cast<int32>(From) + static_cast<int32>(To)) % 2 == 0 ? 18000.0f : -18000.0f;
		const FVector Mid = (A + B) * 0.5f + Perpendicular * Bend;
		Road.Waypoints = { A, Mid, B };
		Road.LengthCm = FVector::Dist(A, Mid) + FVector::Dist(Mid, B);
		Roads.Add(Road);
	};

	AddRoad(ELastNeonRegion::BielskoBiala, ELastNeonRegion::Katowice, EWorldRoadType::Regional, TEXT("Droga Beskidzka"));
	AddRoad(ELastNeonRegion::BielskoBiala, ELastNeonRegion::Krakow, EWorldRoadType::Regional, TEXT("Trakt Podbeskidzki"));
	AddRoad(ELastNeonRegion::Katowice, ELastNeonRegion::Krakow, EWorldRoadType::Highway, TEXT("Autostrada A4 — Śląsk"));
	AddRoad(ELastNeonRegion::Katowice, ELastNeonRegion::Opole, EWorldRoadType::Highway, TEXT("Autostrada A4 — Opole"));
	AddRoad(ELastNeonRegion::Opole, ELastNeonRegion::Wroclaw, EWorldRoadType::Highway, TEXT("Autostrada A4 — Dolny Śląsk"));
	AddRoad(ELastNeonRegion::Wroclaw, ELastNeonRegion::ZielonaGora, EWorldRoadType::Regional, TEXT("Droga Lubuska"));
	AddRoad(ELastNeonRegion::ZielonaGora, ELastNeonRegion::GorzowWielkopolski, EWorldRoadType::Regional, TEXT("Droga Nadodrzańska"));
	AddRoad(ELastNeonRegion::GorzowWielkopolski, ELastNeonRegion::Szczecin, EWorldRoadType::Regional, TEXT("Droga Pomorska"));
	AddRoad(ELastNeonRegion::GorzowWielkopolski, ELastNeonRegion::Poznan, EWorldRoadType::Regional, TEXT("Droga Wielkopolska"));
	AddRoad(ELastNeonRegion::Poznan, ELastNeonRegion::Bydgoszcz, EWorldRoadType::Regional, TEXT("Droga Kujawska"));
	AddRoad(ELastNeonRegion::Bydgoszcz, ELastNeonRegion::Torun, EWorldRoadType::Regional, TEXT("Droga Nadwiślańska"));
	AddRoad(ELastNeonRegion::Torun, ELastNeonRegion::Gdansk, EWorldRoadType::Highway, TEXT("Autostrada A1 — Pomorze"));
	AddRoad(ELastNeonRegion::Gdansk, ELastNeonRegion::Olsztyn, EWorldRoadType::Regional, TEXT("Droga Mazurska"));
	AddRoad(ELastNeonRegion::Olsztyn, ELastNeonRegion::Bialystok, EWorldRoadType::Regional, TEXT("Droga Podlaska"));
	AddRoad(ELastNeonRegion::Bialystok, ELastNeonRegion::Warszawa, EWorldRoadType::Regional, TEXT("Droga Białostocka"));
	AddRoad(ELastNeonRegion::Warszawa, ELastNeonRegion::Torun, EWorldRoadType::Regional, TEXT("Droga Toruńska"));
	AddRoad(ELastNeonRegion::Warszawa, ELastNeonRegion::Lodz, EWorldRoadType::Highway, TEXT("Autostrada A2 — Centrum"));
	AddRoad(ELastNeonRegion::Lodz, ELastNeonRegion::Poznan, EWorldRoadType::Highway, TEXT("Autostrada A2 — Wielkopolska"));
	AddRoad(ELastNeonRegion::Lodz, ELastNeonRegion::Kielce, EWorldRoadType::Regional, TEXT("Droga Świętokrzyska"));
	AddRoad(ELastNeonRegion::Kielce, ELastNeonRegion::Krakow, EWorldRoadType::Regional, TEXT("Droga Małopolska"));
	AddRoad(ELastNeonRegion::Krakow, ELastNeonRegion::Rzeszow, EWorldRoadType::Highway, TEXT("Autostrada A4 — Podkarpacie"));
	AddRoad(ELastNeonRegion::Rzeszow, ELastNeonRegion::Lublin, EWorldRoadType::Regional, TEXT("Droga Lubelska"));
	AddRoad(ELastNeonRegion::Lublin, ELastNeonRegion::Warszawa, EWorldRoadType::Regional, TEXT("Droga Lubelska — Warszawa"));
	AddRoad(ELastNeonRegion::Lublin, ELastNeonRegion::Kielce, EWorldRoadType::Regional, TEXT("Trakt Sandomierski"));
	AddRoad(ELastNeonRegion::Wroclaw, ELastNeonRegion::Poznan, EWorldRoadType::Regional, TEXT("Droga Poznańska"));
	AddRoad(ELastNeonRegion::Lodz, ELastNeonRegion::Katowice, EWorldRoadType::Highway, TEXT("Autostrada A1 — Śląsk"));
	AddRoad(ELastNeonRegion::Kielce, ELastNeonRegion::Warszawa, EWorldRoadType::Regional, TEXT("Droga Radomska"));
	AddRoad(ELastNeonRegion::Torun, ELastNeonRegion::Olsztyn, EWorldRoadType::Regional, TEXT("Droga Warmińska"));
	AddRoad(ELastNeonRegion::Szczecin, ELastNeonRegion::Poznan, EWorldRoadType::Highway, TEXT("Droga S3 — Poznań"));
	AddRoad(ELastNeonRegion::ZielonaGora, ELastNeonRegion::Poznan, EWorldRoadType::Regional, TEXT("Droga Zielonogórska"));
	AddRoad(ELastNeonRegion::BielskoBiala, ELastNeonRegion::Opole, EWorldRoadType::Trail, TEXT("Szlak Beskidzko-Opolski"));
	AddRoad(ELastNeonRegion::Rzeszow, ELastNeonRegion::Kielce, EWorldRoadType::Trail, TEXT("Szlak Pogórza"));
	AddRoad(ELastNeonRegion::Szczecin, ELastNeonRegion::Bydgoszcz, EWorldRoadType::Regional, TEXT("Droga Wybrzeża Zachodniego"));
}

void UWorldMapSubsystem::BuildPortalNetwork()
{
	PortalRoutes.Reset();

	auto AddPortal = [this](const TCHAR* Name, ELastNeonRegion From, ELastNeonRegion To,
		const FVector& FromOffset, const FVector& ToOffset)
	{
		const FRegionDefinition* FromDef = RegionDefinitions.Find(From);
		const FRegionDefinition* ToDef = RegionDefinitions.Find(To);
		if (!FromDef || !ToDef)
		{
			return;
		}
		FPortalRoute Route;
		Route.Name = FName(Name);
		Route.FromRegion = From;
		Route.ToRegion = To;
		Route.FromLocation = FromDef->Center + FromOffset;
		Route.ToLocation = ToDef->Center + ToOffset;
		Route.EnergyCost = 30.0f;
		Route.ManaCost = 20.0f;
		Route.CooldownSeconds = 120.0f;
		PortalRoutes.Add(Route);
	};

	AddPortal(TEXT("Portal_Bielsko_Warszawa"), ELastNeonRegion::BielskoBiala, ELastNeonRegion::Warszawa, FVector(-40000.0f, 45000.0f, 0.0f), FVector(40000.0f, 40000.0f, 0.0f));
	AddPortal(TEXT("Portal_Gdansk_Krakow"), ELastNeonRegion::Gdansk, ELastNeonRegion::Krakow, FVector(-30000.0f, -30000.0f, 0.0f), FVector(25000.0f, -25000.0f, 0.0f));
	AddPortal(TEXT("Portal_Poznan_Lublin"), ELastNeonRegion::Poznan, ELastNeonRegion::Lublin, FVector(30000.0f, -30000.0f, 0.0f), FVector(-30000.0f, -30000.0f, 0.0f));
	AddPortal(TEXT("Portal_Szczecin_Olsztyn"), ELastNeonRegion::Szczecin, ELastNeonRegion::Olsztyn, FVector(-20000.0f, 30000.0f, 0.0f), FVector(-25000.0f, -25000.0f, 0.0f));
}


void UWorldMapSubsystem::BuildSeaNetwork()
{
	Islands.Reset();
	Ports.Reset();
	SeaRoutes.Reset();
	Bridges.Reset();

	// --- Wyspy archipelagu: granice lądu = suma regionów + pas wybrzeża ---
	struct FIslandSeed
	{
		EIslandId Island;
		const TCHAR* Character;
		bool bHasCliffs;
		int32 BayCount;
	};
	const TArray<FIslandSeed> IslandSeeds = {
		{ EIslandId::South, TEXT("Góry południa: Beskidy, Tatry i Bieszczady; miasta w dolinach, klify nad morzem."), true, 3 },
		{ EIslandId::Central, TEXT("Neonowe serce archipelagu: Warszawa i Łódź, niziny i ruiny przemysłowe."), false, 2 },
		{ EIslandId::West, TEXT("Dolina Odry i Warty: Wrocław, Poznań, lasy lubuskie; bezpieczne wody zachodu."), false, 4 },
		{ EIslandId::North, TEXT("Wybrzeże Bałtyku: Gdańsk, Szczecin, Bydgoszcz i Toruń; porty, klify i latarnie."), true, 5 },
		{ EIslandId::Lakes, TEXT("Mazury: kraina jezior, zatok i świetlików nad wodą; magia wody."), false, 6 },
		{ EIslandId::Primeval, TEXT("Puszcza Białowieska: prastary las od brzegu do brzegu, strażnicy-golemy."), false, 2 },
		{ EIslandId::East, TEXT("Wyżyny lubelskie i świętokrzyskie: Lublin i Kielce, trakty wschodu."), true, 2 },
	};
	for (const FIslandSeed& Seed : IslandSeeds)
	{
		FIslandDefinition Island;
		Island.Island = Seed.Island;
		Island.DisplayName = GetIslandDisplayName(Seed.Island);
		Island.Character = Seed.Character;
		Island.bHasCliffs = Seed.bHasCliffs;
		Island.BayCount = Seed.BayCount;
		FBox LandBounds(ForceInit);
		for (const ELastNeonRegion Region : AllRegions)
		{
			const FRegionDefinition* Definition = RegionDefinitions.Find(Region);
			if (Definition && Definition->Island == Seed.Island)
			{
				Island.Regions.Add(Region);
				LandBounds += Definition->Bounds;
			}
		}
		// Pas wybrzeża: ląd wyspy wystaje poza regiony o plaże i zatoki;
		// dalej zaczyna się morze (IsLocationOnLand rozstrzyga przynależność).
		LandBounds = LandBounds.ExpandBy(FVector(9000.0f, 9000.0f, 0.0f));
		Island.LandBounds = LandBounds;
		Island.Center = LandBounds.GetCenter();
		Islands.Add(Island);
	}

	// --- Porty: dwa na wyspę (główny + pomocniczy) ---
	auto AddPort = [this](const TCHAR* Name, const TCHAR* DisplayName, ELastNeonRegion Region,
		const FVector& Offset, bool bMainPort)
	{
		const FRegionDefinition* Definition = RegionDefinitions.Find(Region);
		if (!Definition)
		{
			return;
		}
		FSeaPort Port;
		Port.Name = FName(Name);
		Port.DisplayName = DisplayName;
		Port.Region = Region;
		Port.Island = Definition->Island;
		Port.Location = Definition->Center + Offset;
		Port.bMainPort = bMainPort;
		Ports.Add(Port);

		// Port jako POI regionu: statki, rynek portowy, tablica łowców przy głównym porcie.
		if (FRegionDefinition* Mutable = RegionDefinitions.Find(Region))
		{
			FWorldPOI POI;
			POI.Name = FName(Name);
			POI.DisplayName = DisplayName;
			POI.Type = EPOIType::Port;
			POI.Region = Region;
			POI.Location = Port.Location;
			Mutable->POIs.Add(POI);
			if (bMainPort)
			{
				FWorldPOI Board;
				Board.Name = FName(*FString::Printf(TEXT("BountyBoard_%s"), *GetLastNeonRegionTagName(Region).ToString()));
				Board.DisplayName = TEXT("Tablica ogłoszeń łowców nagród");
				Board.Type = EPOIType::BountyBoard;
				Board.Region = Region;
				Board.Location = Port.Location + FVector(1200.0f, 1200.0f, 0.0f);
				Mutable->POIs.Add(Board);
			}
		}
	};
	AddPort(TEXT("Port_Krakow"), TEXT("Port Wawelski — Kraków"), ELastNeonRegion::Krakow, FVector(-60000.0f, -30000.0f, 0.0f), true);
	AddPort(TEXT("Port_Bielsko"), TEXT("Przystań Beskidzka — Bielsko-Biała"), ELastNeonRegion::BielskoBiala, FVector(-65000.0f, 40000.0f, 0.0f), false);
	AddPort(TEXT("Port_Warszawa"), TEXT("Port Praski — Warszawa"), ELastNeonRegion::Warszawa, FVector(60000.0f, 50000.0f, 0.0f), true);
	AddPort(TEXT("Port_Lodz"), TEXT("Przystań Fabryczna — Łódź"), ELastNeonRegion::Lodz, FVector(55000.0f, -45000.0f, 0.0f), false);
	AddPort(TEXT("Port_Wroclaw"), TEXT("Port Odrzański — Wrocław"), ELastNeonRegion::Wroclaw, FVector(50000.0f, -55000.0f, 0.0f), true);
	AddPort(TEXT("Port_Poznan"), TEXT("Przystań Maltańska — Poznań"), ELastNeonRegion::Poznan, FVector(60000.0f, 40000.0f, 0.0f), false);
	AddPort(TEXT("Port_Gdansk"), TEXT("Port Bałtycki — Gdańsk"), ELastNeonRegion::Gdansk, FVector(65000.0f, -20000.0f, 0.0f), true);
	AddPort(TEXT("Port_Szczecin"), TEXT("Port Szczeciński"), ELastNeonRegion::Szczecin, FVector(60000.0f, -50000.0f, 0.0f), false);
	AddPort(TEXT("Port_Olsztyn"), TEXT("Port Mazurski — Olsztyn"), ELastNeonRegion::Olsztyn, FVector(-50000.0f, -55000.0f, 0.0f), true);
	AddPort(TEXT("Port_Gizycko"), TEXT("Przystań Giżycka"), ELastNeonRegion::Olsztyn, FVector(30000.0f, 35000.0f, 0.0f), false);
	AddPort(TEXT("Port_Bialystok"), TEXT("Przystań Puszczańska — Białystok"), ELastNeonRegion::Bialystok, FVector(-55000.0f, -50000.0f, 0.0f), true);
	AddPort(TEXT("Port_Suwalki"), TEXT("Przystań Suwalska"), ELastNeonRegion::Bialystok, FVector(65000.0f, 15000.0f, 0.0f), false);
	AddPort(TEXT("Port_Lublin"), TEXT("Port Lubelski"), ELastNeonRegion::Lublin, FVector(50000.0f, 45000.0f, 0.0f), true);
	AddPort(TEXT("Port_Sandomierz"), TEXT("Przystań Sandomierska — Kielce"), ELastNeonRegion::Kielce, FVector(-15000.0f, 60000.0f, 0.0f), false);

	// Lokacje specjalne archipelagu: latarnie, kryjówki gildii, wodospady.
	auto AddSpecialPOI = [this](ELastNeonRegion Region, const TCHAR* Name, const TCHAR* DisplayName,
		EPOIType Type, const FVector& Offset)
	{
		if (FRegionDefinition* Definition = RegionDefinitions.Find(Region))
		{
			FWorldPOI POI;
			POI.Name = FName(Name);
			POI.DisplayName = DisplayName;
			POI.Type = Type;
			POI.Region = Region;
			POI.Location = Definition->Center + Offset;
			Definition->POIs.Add(POI);
		}
	};
	AddSpecialPOI(ELastNeonRegion::Gdansk, TEXT("Lighthouse_Gdansk"), TEXT("Latarnia Bałtycka"), EPOIType::Lighthouse, FVector(70000.0f, 20000.0f, 0.0f));
	AddSpecialPOI(ELastNeonRegion::Szczecin, TEXT("Lighthouse_Swinoujscie"), TEXT("Latarnia Świnoujska"), EPOIType::Lighthouse, FVector(65000.0f, -55000.0f, 0.0f));
	AddSpecialPOI(ELastNeonRegion::Olsztyn, TEXT("Lighthouse_Mazury"), TEXT("Latarnia Jeziorna"), EPOIType::Lighthouse, FVector(-55000.0f, -60000.0f, 0.0f));
	AddSpecialPOI(ELastNeonRegion::Krakow, TEXT("GuildHideout_Krakow"), TEXT("Kryjówka gildii zabójców — Kraków"), EPOIType::GuildHideout, FVector(-45000.0f, -55000.0f, 0.0f));
	AddSpecialPOI(ELastNeonRegion::Szczecin, TEXT("GuildHideout_Szczecin"), TEXT("Kryjówka gildii zabójców — Szczecin"), EPOIType::GuildHideout, FVector(-55000.0f, 40000.0f, 0.0f));
	AddSpecialPOI(ELastNeonRegion::Warszawa, TEXT("GuildHideout_Warszawa"), TEXT("Kryjówka gildii zabójców — Warszawa"), EPOIType::GuildHideout, FVector(-65000.0f, -60000.0f, 0.0f));
	AddSpecialPOI(ELastNeonRegion::BielskoBiala, TEXT("Waterfall_Beskidy"), TEXT("Wodospad Beskidzki"), EPOIType::Waterfall, FVector(-55000.0f, 50000.0f, 0.0f));
	AddSpecialPOI(ELastNeonRegion::Rzeszow, TEXT("Waterfall_Bieszczady"), TEXT("Wodospad Bieszczadzki"), EPOIType::Waterfall, FVector(-50000.0f, 35000.0f, 0.0f));
	// Tablice łowców także w miastach centralnych wysp bez głównego portu w centrum.
	AddSpecialPOI(ELastNeonRegion::Warszawa, TEXT("BountyBoard_WarszawaCity"), TEXT("Tablica ogłoszeń łowców — Warszawa"), EPOIType::BountyBoard, FVector(2000.0f, -2000.0f, 0.0f));
	AddSpecialPOI(ELastNeonRegion::Wroclaw, TEXT("BountyBoard_WroclawCity"), TEXT("Tablica ogłoszeń łowców — Wrocław"), EPOIType::BountyBoard, FVector(2000.0f, -2000.0f, 0.0f));

	// --- Trasy morskie między portami ---
	auto FindPort = [this](FName PortName) -> const FSeaPort*
	{
		for (const FSeaPort& Port : Ports)
		{
			if (Port.Name == PortName)
			{
				return &Port;
			}
		}
		return nullptr;
	};
	auto AddSeaRoute = [this, &FindPort](const TCHAR* Name, const TCHAR* DisplayName,
		const TCHAR* FromPortName, const TCHAR* ToPortName, float TravelMinutes)
	{
		const FSeaPort* From = FindPort(FName(FromPortName));
		const FSeaPort* To = FindPort(FName(ToPortName));
		if (!From || !To)
		{
			return;
		}
		FSeaRoute Route;
		Route.Name = FName(Name);
		Route.DisplayName = DisplayName;
		Route.FromPort = From->Name;
		Route.ToPort = To->Name;
		Route.FromRegion = From->Region;
		Route.ToRegion = To->Region;
		Route.TravelMinutes = TravelMinutes;
		const FVector A = From->Location;
		const FVector B = To->Location;
		const FVector Direction = (B - A).GetSafeNormal2D();
		const FVector Perpendicular(-Direction.Y, Direction.X, 0.0f);
		const FVector MidSea = (A + B) * 0.5f + Perpendicular * 22000.0f;
		Route.Waypoints = { A, MidSea, B };
		Route.LengthCm = FVector::Dist(A, MidSea) + FVector::Dist(MidSea, B);
		SeaRoutes.Add(Route);
	};
	AddSeaRoute(TEXT("Sea_Krakow_Warszawa"), TEXT("Szlak Wiślany Południe–Centrum"), TEXT("Port_Krakow"), TEXT("Port_Warszawa"), 35.0f);
	AddSeaRoute(TEXT("Sea_Krakow_Lublin"), TEXT("Szlak Podkarpacki"), TEXT("Port_Krakow"), TEXT("Port_Lublin"), 25.0f);
	AddSeaRoute(TEXT("Sea_Bielsko_Wroclaw"), TEXT("Szlak Beskidzko-Odrzański"), TEXT("Port_Bielsko"), TEXT("Port_Wroclaw"), 30.0f);
	AddSeaRoute(TEXT("Sea_Wroclaw_Szczecin"), TEXT("Szlak Odrzański"), TEXT("Port_Wroclaw"), TEXT("Port_Szczecin"), 40.0f);
	AddSeaRoute(TEXT("Sea_Poznan_Gdansk"), TEXT("Szlak Wielkopolsko-Bałtycki"), TEXT("Port_Poznan"), TEXT("Port_Gdansk"), 45.0f);
	AddSeaRoute(TEXT("Sea_Gdansk_Warszawa"), TEXT("Szlak Bałtyk–Centrum"), TEXT("Port_Gdansk"), TEXT("Port_Warszawa"), 40.0f);
	AddSeaRoute(TEXT("Sea_Gdansk_Olsztyn"), TEXT("Szlak Zalewowy"), TEXT("Port_Gdansk"), TEXT("Port_Olsztyn"), 20.0f);
	AddSeaRoute(TEXT("Sea_Olsztyn_Bialystok"), TEXT("Szlak Jeziorny"), TEXT("Port_Gizycko"), TEXT("Port_Suwalki"), 25.0f);
	AddSeaRoute(TEXT("Sea_Warszawa_Bialystok"), TEXT("Szlak Podlaski"), TEXT("Port_Warszawa"), TEXT("Port_Bialystok"), 30.0f);
	AddSeaRoute(TEXT("Sea_Warszawa_Lublin"), TEXT("Szlak Wschodni"), TEXT("Port_Warszawa"), TEXT("Port_Lublin"), 25.0f);
	AddSeaRoute(TEXT("Sea_Lodz_Wroclaw"), TEXT("Szlak Centralno-Zachodni"), TEXT("Port_Lodz"), TEXT("Port_Wroclaw"), 30.0f);
	AddSeaRoute(TEXT("Sea_Lodz_Krakow"), TEXT("Szlak Centralno-Południowy"), TEXT("Port_Lodz"), TEXT("Port_Krakow"), 35.0f);
	AddSeaRoute(TEXT("Sea_Sandomierz_Krakow"), TEXT("Szlak Sandomierski"), TEXT("Port_Sandomierz"), TEXT("Port_Krakow"), 20.0f);
	AddSeaRoute(TEXT("Sea_Szczecin_Gdansk"), TEXT("Szlak Bałtycki Zachód–Wschód"), TEXT("Port_Szczecin"), TEXT("Port_Gdansk"), 50.0f);

	// --- Mosty między bliskimi wyspami ---
	auto AddBridge = [this](const TCHAR* Name, const TCHAR* DisplayName,
		ELastNeonRegion From, ELastNeonRegion To, float TravelMinutes)
	{
		const FRegionDefinition* FromDef = RegionDefinitions.Find(From);
		const FRegionDefinition* ToDef = RegionDefinitions.Find(To);
		if (!FromDef || !ToDef)
		{
			return;
		}
		FIslandBridge Bridge;
		Bridge.Name = FName(Name);
		Bridge.DisplayName = DisplayName;
		Bridge.FromRegion = From;
		Bridge.ToRegion = To;
		Bridge.TravelMinutes = TravelMinutes;
		const FVector Mid = (FromDef->Center + ToDef->Center) * 0.5f;
		Bridge.FromLocation = FMath::Lerp(FromDef->Center, Mid, 0.72f);
		Bridge.ToLocation = FMath::Lerp(ToDef->Center, Mid, 0.72f);
		Bridges.Add(Bridge);
	};
	AddBridge(TEXT("Bridge_Poznan_Torun"), TEXT("Most Kujawski — Poznań ↔ Toruń"), ELastNeonRegion::Poznan, ELastNeonRegion::Torun, 8.0f);
	AddBridge(TEXT("Bridge_Lodz_Kielce"), TEXT("Most Świętokrzyski — Łódź ↔ Kielce"), ELastNeonRegion::Lodz, ELastNeonRegion::Kielce, 8.0f);
	AddBridge(TEXT("Bridge_Krakow_Kielce"), TEXT("Most Małopolski — Kraków ↔ Kielce"), ELastNeonRegion::Krakow, ELastNeonRegion::Kielce, 7.0f);
	AddBridge(TEXT("Bridge_Gdansk_Olsztyn"), TEXT("Most Zalewowy — Gdańsk ↔ Olsztyn"), ELastNeonRegion::Gdansk, ELastNeonRegion::Olsztyn, 10.0f);
	AddBridge(TEXT("Bridge_Warszawa_Olsztyn"), TEXT("Most Warmiński — Warszawa ↔ Olsztyn"), ELastNeonRegion::Warszawa, ELastNeonRegion::Olsztyn, 12.0f);

	// Sąsiedztwa streamingu: regiony tej samej wyspy w zasięgu siatki
	// oraz regiony połączone mostem. Morze nie streamuje regionów lądowych.
	for (const ELastNeonRegion Region : AllRegions)
	{
		FRegionDefinition* Definition = RegionDefinitions.Find(Region);
		if (!Definition)
		{
			continue;
		}
		TArray<ELastNeonRegion> NewNeighbors;
		for (const ELastNeonRegion Other : AllRegions)
		{
			if (Other == Region)
			{
				continue;
			}
			const FRegionDefinition* OtherDef = RegionDefinitions.Find(Other);
			if (!OtherDef)
			{
				continue;
			}
			const bool bSameIslandNear = OtherDef->Island == Definition->Island
				&& FVector::Dist2D(Definition->Center, OtherDef->Center) <= 230000.0f;
			bool bBridgeLinked = false;
			for (const FIslandBridge& Bridge : Bridges)
			{
				bBridgeLinked |= (Bridge.FromRegion == Region && Bridge.ToRegion == Other)
					|| (Bridge.ToRegion == Region && Bridge.FromRegion == Other);
			}
			if (bSameIslandNear || bBridgeLinked)
			{
				NewNeighbors.Add(Other);
			}
		}
		Definition->Neighbors = NewNeighbors;
	}
}

bool UWorldMapSubsystem::GetIslandDefinition(EIslandId Island, FIslandDefinition& OutDefinition) const
{
	for (const FIslandDefinition& Definition : Islands)
	{
		if (Definition.Island == Island)
		{
			OutDefinition = Definition;
			return true;
		}
	}
	return false;
}

TArray<ELastNeonRegion> UWorldMapSubsystem::GetRegionsOnIsland(EIslandId Island) const
{
	FIslandDefinition Definition;
	return GetIslandDefinition(Island, Definition) ? Definition.Regions : TArray<ELastNeonRegion>();
}

bool UWorldMapSubsystem::IsLocationOnLand(FVector Location) const
{
	for (const FIslandDefinition& Island : Islands)
	{
		if (Location.X >= Island.LandBounds.Min.X && Location.X <= Island.LandBounds.Max.X
			&& Location.Y >= Island.LandBounds.Min.Y && Location.Y <= Island.LandBounds.Max.Y)
		{
			return true;
		}
	}
	return false;
}

EIslandId UWorldMapSubsystem::GetIslandAtLocation(FVector Location) const
{
	EIslandId BestIsland = EIslandId::South;
	double BestDistanceSq = TNumericLimits<double>::Max();
	for (const FIslandDefinition& Island : Islands)
	{
		const double DistanceSq = FVector::DistSquaredXY(Location, Island.Center);
		if (DistanceSq < BestDistanceSq)
		{
			BestDistanceSq = DistanceSq;
			BestIsland = Island.Island;
		}
	}
	return BestIsland;
}

TArray<FSeaPort> UWorldMapSubsystem::GetPortsOnIsland(EIslandId Island) const
{
	TArray<FSeaPort> Result;
	for (const FSeaPort& Port : Ports)
	{
		if (Port.Island == Island)
		{
			Result.Add(Port);
		}
	}
	return Result;
}

bool UWorldMapSubsystem::GetNearestPort(FVector Location, FSeaPort& OutPort) const
{
	bool bFound = false;
	double BestDistanceSq = TNumericLimits<double>::Max();
	for (const FSeaPort& Port : Ports)
	{
		const double DistanceSq = FVector::DistSquaredXY(Location, Port.Location);
		if (DistanceSq < BestDistanceSq)
		{
			BestDistanceSq = DistanceSq;
			OutPort = Port;
			bFound = true;
		}
	}
	return bFound;
}

bool UWorldMapSubsystem::FindTravelRoute(ELastNeonRegion From, ELastNeonRegion To, bool bAllowPortals,
	TArray<FTravelLeg>& OutLegs, float& OutTotalSeconds) const
{
	OutLegs.Reset();
	OutTotalSeconds = 0.0f;
	if (From == To)
	{
		return true;
	}

	struct FEdge
	{
		ELastNeonRegion To;
		ETravelMode Mode;
		FString Label;
		float Seconds;
	};
	TMap<ELastNeonRegion, TArray<FEdge>> Graph;
	auto AddEdge = [&Graph](ELastNeonRegion A, ELastNeonRegion B, ETravelMode Mode, const FString& Label, float Seconds)
	{
		Graph.FindOrAdd(A).Add(FEdge{ B, Mode, Label, Seconds });
		Graph.FindOrAdd(B).Add(FEdge{ A, Mode, Label, Seconds });
	};
	// Drogi wyspy: czas pojazdem/sprintem (420 cm/s) — podróż, nie spacer.
	for (const FWorldRoad& Road : Roads)
	{
		AddEdge(Road.FromRegion, Road.ToRegion, ETravelMode::Land, Road.DisplayName, Road.LengthCm / 420.0f);
	}
	for (const FSeaRoute& Route : SeaRoutes)
	{
		AddEdge(Route.FromRegion, Route.ToRegion, ETravelMode::Sea, Route.DisplayName, Route.TravelMinutes * 60.0f);
	}
	for (const FIslandBridge& Bridge : Bridges)
	{
		AddEdge(Bridge.FromRegion, Bridge.ToRegion, ETravelMode::Bridge, Bridge.DisplayName, Bridge.TravelMinutes * 60.0f);
	}
	if (bAllowPortals)
	{
		for (const FPortalRoute& Portal : PortalRoutes)
		{
			AddEdge(Portal.FromRegion, Portal.ToRegion, ETravelMode::Portal, Portal.Name.ToString(), 60.0f);
		}
	}

	// Dijkstra po czasie podróży.
	TMap<ELastNeonRegion, float> Distance;
	TMap<ELastNeonRegion, TPair<ELastNeonRegion, FEdge>> CameFrom;
	TSet<ELastNeonRegion> Visited;
	Distance.Add(From, 0.0f);
	while (true)
	{
		ELastNeonRegion Current = From;
		float Best = TNumericLimits<float>::Max();
		bool bFound = false;
		for (const TPair<ELastNeonRegion, float>& Pair : Distance)
		{
			if (!Visited.Contains(Pair.Key) && Pair.Value < Best)
			{
				Best = Pair.Value;
				Current = Pair.Key;
				bFound = true;
			}
		}
		if (!bFound || Current == To)
		{
			break;
		}
		Visited.Add(Current);
		const TArray<FEdge>* Edges = Graph.Find(Current);
		if (!Edges)
		{
			continue;
		}
		for (const FEdge& Edge : *Edges)
		{
			const float NewDistance = Best + Edge.Seconds;
			const float* Known = Distance.Find(Edge.To);
			if (!Known || NewDistance < *Known)
			{
				Distance.Add(Edge.To, NewDistance);
				CameFrom.Add(Edge.To, TPair<ELastNeonRegion, FEdge>(Current, Edge));
			}
		}
	}
	if (!Distance.Contains(To))
	{
		return false;
	}
	OutTotalSeconds = Distance[To];
	ELastNeonRegion Step = To;
	while (Step != From)
	{
		const TPair<ELastNeonRegion, FEdge>* Entry = CameFrom.Find(Step);
		if (!Entry)
		{
			OutLegs.Reset();
			OutTotalSeconds = 0.0f;
			return false;
		}
		FTravelLeg Leg;
		Leg.FromRegion = Entry->Key;
		Leg.ToRegion = Step;
		Leg.Mode = Entry->Value.Mode;
		Leg.Label = Entry->Value.Label;
		Leg.TravelSeconds = Entry->Value.Seconds;
		OutLegs.Insert(Leg, 0);
		Step = Entry->Key;
	}
	return true;
}

float UWorldMapSubsystem::GetArchipelagoExplorationHours() const
{
	// Zwiedzenie archipelagu: drzewo podróży przez wszystkie regiony
	// (trasy z FindTravelRoute bez portali) + krótkie postoje w regionach.
	// Cel projektowy Wiktora: ok. 5 godzin.
	float TravelSeconds = 0.0f;
	TSet<ELastNeonRegion> Visited;
	ELastNeonRegion Current = ELastNeonRegion::BielskoBiala;
	Visited.Add(Current);
	while (Visited.Num() < AllRegions.Num())
	{
		float BestSeconds = TNumericLimits<float>::Max();
		ELastNeonRegion BestRegion = Current;
		TArray<FTravelLeg> BestLegs;
		for (const ELastNeonRegion Region : AllRegions)
		{
			if (Visited.Contains(Region))
			{
				continue;
			}
			TArray<FTravelLeg> Legs;
			float Seconds = 0.0f;
			if (FindTravelRoute(Current, Region, false, Legs, Seconds) && Seconds < BestSeconds)
			{
				BestSeconds = Seconds;
				BestRegion = Region;
				BestLegs = Legs;
			}
		}
		if (BestSeconds == TNumericLimits<float>::Max())
		{
			break;
		}
		TravelSeconds += BestSeconds;
		for (const FTravelLeg& Leg : BestLegs)
		{
			Visited.Add(Leg.ToRegion);
		}
		Current = BestRegion;
	}
	const float StopSeconds = AllRegions.Num() * 180.0f; // 3 min postoju na region
	return (TravelSeconds + StopSeconds) / 3600.0f;
}

TArray<FWorldRoad> UWorldMapSubsystem::GetRoadsFromRegion(ELastNeonRegion Region) const
{
	TArray<FWorldRoad> Result;
	for (const FWorldRoad& Road : Roads)
	{
		if (Road.FromRegion == Region || Road.ToRegion == Region)
		{
			Result.Add(Road);
		}
	}
	return Result;
}

bool UWorldMapSubsystem::FindRoadRoute(ELastNeonRegion From, ELastNeonRegion To,
	TArray<ELastNeonRegion>& OutRoute, float& OutLengthCm) const
{
	OutRoute.Reset();
	OutLengthCm = 0.0f;
	if (From == To)
	{
		OutRoute.Add(From);
		return true;
	}

	// BFS po sieci dróg (droga = krawędź między regionami).
	TMap<ELastNeonRegion, ELastNeonRegion> CameFrom;
	TMap<ELastNeonRegion, float> Distance;
	TArray<ELastNeonRegion> Queue;
	Queue.Add(From);
	Distance.Add(From, 0.0f);
	int32 QueueIndex = 0;
	while (QueueIndex < Queue.Num())
	{
		const ELastNeonRegion Current = Queue[QueueIndex++];
		if (Current == To)
		{
			break;
		}
		for (const FWorldRoad& Road : Roads)
		{
			ELastNeonRegion Next;
			if (Road.FromRegion == Current)
			{
				Next = Road.ToRegion;
			}
			else if (Road.ToRegion == Current)
			{
				Next = Road.FromRegion;
			}
			else
			{
				continue;
			}
			if (!Distance.Contains(Next))
			{
				Distance.Add(Next, Distance[Current] + Road.LengthCm);
				CameFrom.Add(Next, Current);
				Queue.Add(Next);
			}
		}
	}
	if (!Distance.Contains(To))
	{
		return false;
	}
	OutLengthCm = Distance[To];
	ELastNeonRegion Step = To;
	while (Step != From)
	{
		OutRoute.Insert(Step, 0);
		Step = CameFrom[Step];
	}
	OutRoute.Insert(From, 0);
	return true;
}

float UWorldMapSubsystem::GetDistanceToNearestRoad(FVector Location) const
{
	float BestDistance = TNumericLimits<float>::Max();
	for (const FWorldRoad& Road : Roads)
	{
		for (int32 Index = 0; Index + 1 < Road.Waypoints.Num(); ++Index)
		{
			const FVector Closest = FMath::ClosestPointOnSegment(Location, Road.Waypoints[Index], Road.Waypoints[Index + 1]);
			BestDistance = FMath::Min(BestDistance, FVector::Dist2D(Location, Closest));
		}
	}
	return BestDistance;
}

bool UWorldMapSubsystem::FindPortalRoute(FName PortalName, FPortalRoute& OutRoute) const
{
	for (const FPortalRoute& Route : PortalRoutes)
	{
		if (Route.Name == PortalName)
		{
			OutRoute = Route;
			return true;
		}
	}
	return false;
}

FBox UWorldMapSubsystem::GetWorldBounds() const
{
	FBox Bounds(ForceInit);
	for (const ELastNeonRegion Region : AllRegions)
	{
		if (const FRegionDefinition* Definition = RegionDefinitions.Find(Region))
		{
			Bounds += Definition->Bounds;
		}
	}
	return Bounds;
}

float UWorldMapSubsystem::GetWorldPerimeterMeters() const
{
	const FBox Bounds = GetWorldBounds();
	const FVector Size = Bounds.GetSize();
	return (Size.X + Size.Y) * 2.0f / 100.0f;
}

float UWorldMapSubsystem::GetEstimatedPerimeterWalkHours(float SpeedCmPerSecond) const
{
	if (SpeedCmPerSecond <= 0.0f)
	{
		return 0.0f;
	}
	// Obwód świata 7,5 x 7,5 km = 30 km; przy 167 cm/s (6 km/h) = ok. 5 h.
	return GetWorldPerimeterMeters() * 100.0f / SpeedCmPerSecond / 3600.0f;
}

bool UWorldMapSubsystem::IsPointInRegionXY(const FRegionDefinition& Definition, const FVector& Location)
{
	return Location.X >= Definition.Bounds.Min.X && Location.X <= Definition.Bounds.Max.X
		&& Location.Y >= Definition.Bounds.Min.Y && Location.Y <= Definition.Bounds.Max.Y;
}

ELastNeonRegion UWorldMapSubsystem::GetRegionAtLocation(FVector Location) const
{
	for (const ELastNeonRegion Region : AllRegions)
	{
		const FRegionDefinition* Definition = RegionDefinitions.Find(Region);
		if (Definition && IsPointInRegionXY(*Definition, Location))
		{
			return Region;
		}
	}

	// Dzicz buforowa poza regionami: najbliższe centrum regionu.
	ELastNeonRegion NearestRegion = ELastNeonRegion::BielskoBiala;
	double BestDistanceSq = TNumericLimits<double>::Max();
	for (const ELastNeonRegion Region : AllRegions)
	{
		const FRegionDefinition* Definition = RegionDefinitions.Find(Region);
		if (!Definition)
		{
			continue;
		}
		const double DistanceSq = FVector::DistSquaredXY(Location, Definition->Center);
		if (DistanceSq < BestDistanceSq)
		{
			BestDistanceSq = DistanceSq;
			NearestRegion = Region;
		}
	}
	return NearestRegion;
}

FVector UWorldMapSubsystem::GetRegionCenter(ELastNeonRegion Region) const
{
	const FRegionDefinition* Definition = RegionDefinitions.Find(Region);
	return Definition ? Definition->Center : FVector::ZeroVector;
}

FVector UWorldMapSubsystem::GetRandomPointInRegion(ELastNeonRegion Region, FRandomStream& Stream) const
{
	const FRegionDefinition* Definition = RegionDefinitions.Find(Region);
	if (!Definition)
	{
		return FVector::ZeroVector;
	}
	return FVector(
		Stream.FRandRange(Definition->Bounds.Min.X, Definition->Bounds.Max.X),
		Stream.FRandRange(Definition->Bounds.Min.Y, Definition->Bounds.Max.Y),
		Definition->Center.Z);
}

bool UWorldMapSubsystem::GetRegionDefinition(ELastNeonRegion Region, FRegionDefinition& OutDefinition) const
{
	const FRegionDefinition* Definition = RegionDefinitions.Find(Region);
	if (!Definition)
	{
		return false;
	}
	OutDefinition = *Definition;
	return true;
}

const FRegionDefinition& UWorldMapSubsystem::GetRegionDefinitionRef(ELastNeonRegion Region) const
{
	static const FRegionDefinition DefaultDefinition;
	const FRegionDefinition* Definition = RegionDefinitions.Find(Region);
	return Definition ? *Definition : DefaultDefinition;
}

TArray<FWorldPOI> UWorldMapSubsystem::GetPOIsInRegion(ELastNeonRegion Region) const
{
	const FRegionDefinition* Definition = RegionDefinitions.Find(Region);
	return Definition ? Definition->POIs : TArray<FWorldPOI>();
}

TArray<FWorldPOI> UWorldMapSubsystem::GetActivePOIsInRegion(ELastNeonRegion Region) const
{
	TArray<FWorldPOI> Result;
	const bool bSeismic = IsRegionSeismic(Region);
	for (const FWorldPOI& POI : GetPOIsInRegion(Region))
	{
		// Szczeliny runiczne istnieją tylko w strefach sejsmicznych.
		if (POI.bSeismicZoneOnly && !bSeismic)
		{
			continue;
		}
		Result.Add(POI);
	}
	return Result;
}

bool UWorldMapSubsystem::FindPOI(FName Name, FWorldPOI& OutPOI) const
{
	for (const ELastNeonRegion Region : AllRegions)
	{
		const FRegionDefinition* Definition = RegionDefinitions.Find(Region);
		if (!Definition)
		{
			continue;
		}
		for (const FWorldPOI& POI : Definition->POIs)
		{
			if (POI.Name == Name)
			{
				OutPOI = POI;
				return true;
			}
		}
	}
	return false;
}

FWorldPOI UWorldMapSubsystem::GetPOI(FName Name) const
{
	FWorldPOI POI;
	FindPOI(Name, POI);
	return POI;
}

TArray<ELastNeonRegion> UWorldMapSubsystem::GetNeighborRegions(ELastNeonRegion Region) const
{
	const FRegionDefinition* Definition = RegionDefinitions.Find(Region);
	return Definition ? Definition->Neighbors : TArray<ELastNeonRegion>();
}

FVector UWorldMapSubsystem::GetSpawnPointForRegion(ELastNeonRegion Region) const
{
	const FRegionDefinition* Definition = RegionDefinitions.Find(Region);
	if (!Definition)
	{
		return FVector::ZeroVector;
	}
	if (!Definition->SpawnPoints.IsEmpty())
	{
		return Definition->SpawnPoints[0];
	}
	for (const FWorldPOI& POI : Definition->POIs)
	{
		if (POI.Type == EPOIType::SpawnPoint)
		{
			return POI.Location;
		}
	}
	return Definition->Center;
}

int32 UWorldMapSubsystem::GetRegionSeismicActivity(ELastNeonRegion Region) const
{
	// Żywy stan NEON-a ma pierwszeństwo: NEON przesuwa aktywność
	// sejsmiczną między regionami w cyklach ewolucji.
	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GameInstance = World->GetGameInstance())
		{
			if (UNeonWorldSubsystem* Neon = GameInstance->GetSubsystem<UNeonWorldSubsystem>())
			{
				return Neon->GetSeismicActivity(Region);
			}
		}
	}
	const FRegionDefinition* Definition = RegionDefinitions.Find(Region);
	return Definition ? Definition->BaseSeismicActivity : 0;
}

bool UWorldMapSubsystem::IsLocationInSeismicZone(FVector Location) const
{
	return GetRegionSeismicActivity(GetRegionAtLocation(Location)) > 0;
}

FNeonRegionState UWorldMapSubsystem::GetLiveRegionState(ELastNeonRegion Region) const
{
	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GameInstance = World->GetGameInstance())
		{
			if (UNeonWorldSubsystem* Neon = GameInstance->GetSubsystem<UNeonWorldSubsystem>())
			{
				return Neon->GetRegionState(Region);
			}
		}
	}

	// Fallback: stan startowy z definicji regionu.
	FNeonRegionState State;
	State.Region = Region;
	if (const FRegionDefinition* Definition = RegionDefinitions.Find(Region))
	{
		State.NeonLevel = Definition->BaseNeonLevel;
		State.MagicLevel = Definition->BaseMagicLevel;
		State.Danger = Definition->BaseDanger;
		State.Vegetation = Definition->BaseVegetation;
		State.SeismicActivity = Definition->BaseSeismicActivity;
	}
	return State;
}

void UWorldMapSubsystem::SetCurrentPlayerRegion(ELastNeonRegion NewRegion)
{
	if (bHasPlayerRegion && NewRegion == CurrentPlayerRegion)
	{
		return;
	}
	const ELastNeonRegion OldRegion = CurrentPlayerRegion;
	const bool bFirstSet = !bHasPlayerRegion;
	CurrentPlayerRegion = NewRegion;
	bHasPlayerRegion = true;

	// Pogoda liczona jest dla regionu gracza.
	if (UWorld* World = GetWorld())
	{
		if (UWeatherSubsystem* Weather = World->GetSubsystem<UWeatherSubsystem>())
		{
			Weather->PlayerRegion = NewRegion;
		}
	}

	if (!bFirstSet)
	{
		OnPlayerRegionChanged.Broadcast(OldRegion, NewRegion);
	}
}

void UWorldMapSubsystem::UpdatePlayerRegion()
{
	if (APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0))
	{
		SetCurrentPlayerRegion(GetRegionAtLocation(PlayerPawn->GetActorLocation()));
	}
}
