#include "World/WorldMapSubsystem.h"
#include "NeonWorldSubsystem.h"
#include "WeatherSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace
{
	/** Rozmiar regionu: 80000 cm = 800 m. */
	constexpr float RegionSize = 80000.0f;
	constexpr float RegionHalfSize = RegionSize * 0.5f;

	/** Granice regionu wokół centrum (Z tylko poglądowe — przynależność liczymy w XY). */
	FBox MakeRegionBounds(const FVector& Center)
	{
		return FBox(
			Center + FVector(-RegionHalfSize, -RegionHalfSize, -5000.0f),
			Center + FVector(RegionHalfSize, RegionHalfSize, 20000.0f));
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

	// Wartości startowe zgodne z UNeonWorldSubsystem::InitializeWorldState.
	// Sejsmika: Kraków 5, Warszawa 7, Gdańsk 3; Bielsko-Biała i Wrocław 0 (bezpieczne).

	// --- Bielsko-Biała: południe, góry Beskidów, region startowy Marcusa ---
	{
		FRegionDefinition* Definition = MakeRegion(ELastNeonRegion::BielskoBiala, EWorldBiome::Mountains,
			FVector(-80000.0f, 0.0f, 0.0f), 2, 2, 1, 3, 0);
		Definition->Neighbors = { ELastNeonRegion::Krakow, ELastNeonRegion::Wroclaw, ELastNeonRegion::Warszawa };
		Definition->SpawnSettings.TreeCount = 200;
		Definition->SpawnSettings.RockCount = 60;
		AddPOI(*Definition, TEXT("NeonHouse_Bielsko"), TEXT("Dom NEON-a"), EPOIType::NeonHouse, FVector(9000.0f, 14000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Camp_Bielsko"), TEXT("Obóz Ocalałych — Bielsko-Biała"), EPOIType::SurvivorCamp, FVector(-6000.0f, -9000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Market_Bielsko"), TEXT("Rynek Bielski"), EPOIType::Market, FVector(-2500.0f, -5500.0f, 0.0f));
		AddPOI(*Definition, TEXT("Portal_Bielsko"), TEXT("Portal Beskidzki"), EPOIType::Portal, FVector(-16000.0f, 19000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Ruins_Bielsko"), TEXT("Ruiny Szyndzielni"), EPOIType::Ruins, FVector(17000.0f, -19000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Spawn_Bielsko"), TEXT("Punkt startowy — Bielsko-Biała"), EPOIType::SpawnPoint, FVector(-4500.0f, -7500.0f, 0.0f));
		AddSpawn(*Definition, FVector(-4500.0f, -7500.0f, 0.0f));
		AddSpawn(*Definition, FVector(-7500.0f, -10500.0f, 0.0f));
	}

	// --- Kraków: południe-wschód, ruiny starego miasta, strefa sejsmiczna (5) ---
	{
		FRegionDefinition* Definition = MakeRegion(ELastNeonRegion::Krakow, EWorldBiome::RuinsCity,
			FVector(-80000.0f, 80000.0f, 0.0f), 3, 2, 3, 1, 5);
		Definition->Neighbors = { ELastNeonRegion::BielskoBiala, ELastNeonRegion::Warszawa };
		Definition->SpawnSettings.RuinCount = 16;
		AddPOI(*Definition, TEXT("Camp_Krakow"), TEXT("Obóz nad Wisłą"), EPOIType::SurvivorCamp, FVector(-6000.0f, -7000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Market_Krakow"), TEXT("Targ na Rynku Głównym"), EPOIType::Market, FVector(0.0f, 0.0f, 0.0f));
		AddPOI(*Definition, TEXT("RuneCircle_Krakow"), TEXT("Krąg Runiczny Wawelu"), EPOIType::RuneCircle, FVector(11000.0f, 9000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Ruins_Krakow"), TEXT("Ruiny Starego Miasta"), EPOIType::Ruins, FVector(-13000.0f, 11000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Anomaly_Krakow"), TEXT("Strefa Anomalii — Kazimierz"), EPOIType::AnomalyZone, FVector(6000.0f, -16000.0f, 0.0f));
		AddPOI(*Definition, TEXT("SeismicCrack_Krakow"), TEXT("Szczelina Runiczna — Podgórze"), EPOIType::AnomalyZone, FVector(19000.0f, -14000.0f, 0.0f), true);
		AddPOI(*Definition, TEXT("Spawn_Krakow"), TEXT("Punkt startowy — Kraków"), EPOIType::SpawnPoint, FVector(-4500.0f, -5500.0f, 0.0f));
		AddSpawn(*Definition, FVector(-4500.0f, -5500.0f, 0.0f));
		AddSpawn(*Definition, FVector(-7500.0f, -8500.0f, 0.0f));
	}

	// --- Wrocław: zachód, dolina Odry, bezpieczny sejsmicznie (0) ---
	{
		FRegionDefinition* Definition = MakeRegion(ELastNeonRegion::Wroclaw, EWorldBiome::RiverValley,
			FVector(0.0f, -80000.0f, 0.0f), 2, 1, 2, 0, 0);
		Definition->Neighbors = { ELastNeonRegion::BielskoBiala, ELastNeonRegion::Gdansk };
		Definition->SpawnSettings.WreckCount = 12;
		AddPOI(*Definition, TEXT("Camp_Wroclaw"), TEXT("Obóz na Odrze"), EPOIType::SurvivorCamp, FVector(-5000.0f, 7000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Market_Wroclaw"), TEXT("Targ Wrocławski"), EPOIType::Market, FVector(-1500.0f, 3500.0f, 0.0f));
		AddPOI(*Definition, TEXT("Ruins_Wroclaw"), TEXT("Ruiny Dzielnic Wrocławia"), EPOIType::Ruins, FVector(13000.0f, -11000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Anomaly_Wroclaw"), TEXT("Anomalia Neonowa — Nadodrze"), EPOIType::AnomalyZone, FVector(-16000.0f, -13000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Spawn_Wroclaw"), TEXT("Punkt startowy — Wrocław"), EPOIType::SpawnPoint, FVector(-3500.0f, 5500.0f, 0.0f));
		AddSpawn(*Definition, FVector(-3500.0f, 5500.0f, 0.0f));
		AddSpawn(*Definition, FVector(-6500.0f, 8500.0f, 0.0f));
	}

	// --- Warszawa: centrum-wschód, neonowe pustkowie, najsilniejsza sejsmika (7) ---
	{
		FRegionDefinition* Definition = MakeRegion(ELastNeonRegion::Warszawa, EWorldBiome::NeonWasteland,
			FVector(0.0f, 80000.0f, 0.0f), 4, 3, 4, 1, 7);
		Definition->Neighbors = { ELastNeonRegion::Krakow, ELastNeonRegion::Gdansk, ELastNeonRegion::BielskoBiala };
		Definition->SpawnSettings.TreeCount = 100;
		Definition->SpawnSettings.RuinCount = 20;
		Definition->SpawnSettings.WreckCount = 16;
		AddPOI(*Definition, TEXT("Camp_Warszawa"), TEXT("Obóz Powiśle"), EPOIType::SurvivorCamp, FVector(-9000.0f, -5000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Market_Warszawa"), TEXT("Bazar Neonowy"), EPOIType::Market, FVector(-4500.0f, -1500.0f, 0.0f));
		AddPOI(*Definition, TEXT("Portal_Warszawa"), TEXT("Portal Warszawski"), EPOIType::Portal, FVector(13000.0f, 13000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Ruins_Warszawa"), TEXT("Ruiny Śródmieścia"), EPOIType::Ruins, FVector(1000.0f, 16000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Anomaly_Warszawa"), TEXT("Strefa Anomalii — Centrum"), EPOIType::AnomalyZone, FVector(6000.0f, 5000.0f, 0.0f));
		AddPOI(*Definition, TEXT("SeismicCrack_Warszawa"), TEXT("Szczelina Runiczna — Praga"), EPOIType::AnomalyZone, FVector(21000.0f, -19000.0f, 0.0f), true);
		AddPOI(*Definition, TEXT("Spawn_Warszawa"), TEXT("Punkt startowy — Warszawa"), EPOIType::SpawnPoint, FVector(-7500.0f, -3500.0f, 0.0f));
		AddSpawn(*Definition, FVector(-7500.0f, -3500.0f, 0.0f));
		AddSpawn(*Definition, FVector(-10500.0f, -6500.0f, 0.0f));
	}

	// --- Gdańsk: północ, wybrzeże Bałtyku, strefa sejsmiczna (3) ---
	{
		FRegionDefinition* Definition = MakeRegion(ELastNeonRegion::Gdansk, EWorldBiome::Coast,
			FVector(80000.0f, 0.0f, 0.0f), 3, 4, 3, 1, 3);
		Definition->Neighbors = { ELastNeonRegion::Wroclaw, ELastNeonRegion::Warszawa };
		Definition->SpawnSettings.RockCount = 30;
		Definition->SpawnSettings.CrowCount = 5;
		AddPOI(*Definition, TEXT("Camp_Gdansk"), TEXT("Obóz Portowy"), EPOIType::SurvivorCamp, FVector(-7000.0f, -9000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Market_Gdansk"), TEXT("Targ Rybny"), EPOIType::Market, FVector(-2500.0f, -4500.0f, 0.0f));
		AddPOI(*Definition, TEXT("RuneCircle_Gdansk"), TEXT("Krąg Runiczny Wybrzeża"), EPOIType::RuneCircle, FVector(16000.0f, 11000.0f, 0.0f));
		AddPOI(*Definition, TEXT("Ruins_Gdansk"), TEXT("Ruiny Stoczni"), EPOIType::Ruins, FVector(9000.0f, -16000.0f, 0.0f));
		AddPOI(*Definition, TEXT("SeismicCrack_Gdansk"), TEXT("Szczelina Runiczna — Żuraw"), EPOIType::AnomalyZone, FVector(-19000.0f, 16000.0f, 0.0f), true);
		AddPOI(*Definition, TEXT("Spawn_Gdansk"), TEXT("Punkt startowy — Gdańsk"), EPOIType::SpawnPoint, FVector(-5500.0f, -7500.0f, 0.0f));
		AddSpawn(*Definition, FVector(-5500.0f, -7500.0f, 0.0f));
		AddSpawn(*Definition, FVector(-8500.0f, -10500.0f, 0.0f));
	}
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
