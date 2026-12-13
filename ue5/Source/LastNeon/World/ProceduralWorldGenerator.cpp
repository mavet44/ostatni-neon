#include "World/ProceduralWorldGenerator.h"
#include "World/WorldMapSubsystem.h"
#include "NeonWorldSubsystem.h"
#include "DestructibleActor.h"
#include "DestructionComponent.h"
#include "Creatures/NeonWolfCharacter.h"
#include "Creatures/RustGolemCharacter.h"
#include "Creatures/RuneFireflyActor.h"
#include "Creatures/RuneCrowCharacter.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

AProceduralWorldGenerator::AProceduralWorldGenerator()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	// Domyślne klasy: goły ADestructibleActor (mesh przypisuje Blueprint)
	// i stworzenia gry. W edytorze podmieniane na wersje z assetami.
	TreeClass = ADestructibleActor::StaticClass();
	RockClass = ADestructibleActor::StaticClass();
	RuinClass = ADestructibleActor::StaticClass();
	WreckClass = ADestructibleActor::StaticClass();
	RuneStoneClass = ADestructibleActor::StaticClass();
	WolfClass = ANeonWolfCharacter::StaticClass();
	GolemClass = ARustGolemCharacter::StaticClass();
	FireflyClass = ARuneFireflyActor::StaticClass();
	CrowClass = ARuneCrowCharacter::StaticClass();
}

void AProceduralWorldGenerator::BeginPlay()
{
	Super::BeginPlay();

	if (UWorldMapSubsystem* WorldMap = GetWorldMap())
	{
		WorldMap->OnPlayerRegionChanged.AddDynamic(this, &AProceduralWorldGenerator::HandlePlayerRegionChanged);
	}

	if (bGenerateOnBeginPlay)
	{
		UpdateActiveRegions();
		GetWorldTimerManager().SetTimer(StreamingTimer, this, &AProceduralWorldGenerator::UpdateActiveRegions, 5.0f, true);
	}
}

void AProceduralWorldGenerator::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(StreamingTimer);
	if (UWorldMapSubsystem* WorldMap = GetWorldMap())
	{
		WorldMap->OnPlayerRegionChanged.RemoveDynamic(this, &AProceduralWorldGenerator::HandlePlayerRegionChanged);
	}
	Super::EndPlay(EndPlayReason);
}

UWorldMapSubsystem* AProceduralWorldGenerator::GetWorldMap() const
{
	return GetWorld() ? GetWorld()->GetSubsystem<UWorldMapSubsystem>() : nullptr;
}

int32 AProceduralWorldGenerator::GetWorldGeneration() const
{
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UNeonWorldSubsystem* Neon = GameInstance->GetSubsystem<UNeonWorldSubsystem>())
		{
			return Neon->WorldGeneration;
		}
	}
	return 0;
}

AProceduralWorldGenerator::FEffectiveCounts AProceduralWorldGenerator::ComputeCounts(
	const FRegionDefinition& Definition, const FNeonRegionState& State) const
{
	const FRegionSpawnSettings& Settings = Definition.SpawnSettings;
	FEffectiveCounts Counts;

	// Etap 4: region 1,5 x 1,5 km ma ok. 3,5x powierzchni dawnego regionu
	// 0,8 x 0,8 km — liczby bazowe skalujemy powierzchnią, a miasta
	// i miasteczka dokładają własne klastry (TownBuildings).
	constexpr float AreaScale = 3.5f;

	// Drzewa rosną z roślinnością (Wrocław Veg 0 = rzadkie zagajniki).
	Counts.Trees = FMath::RoundToInt(Settings.TreeCount * AreaScale * (0.25f + 0.25f * State.Vegetation) * TreeDensityMultiplier);
	// Góry = więcej skał.
	const float RockBiomeScale = Definition.Biome == EWorldBiome::Mountains ? 1.5f
		: Definition.Biome == EWorldBiome::Highlands ? 1.25f : 1.0f;
	Counts.Rocks = FMath::RoundToInt(Settings.RockCount * AreaScale * RockBiomeScale * RockDensityMultiplier);
	// Puszcza Białowieska: prastary las — gęstsze drzewa, strażnicy-golemy
	// i więcej świetlików (wyjątkowe stworzenia puszczy).
	if (Definition.Biome == EWorldBiome::PrimevalForest)
	{
		Counts.Trees = FMath::RoundToInt(Counts.Trees * 1.6f);
	}
	// Neon i zagrożenie zostawiają więcej ruin i wraków.
	Counts.Ruins = FMath::RoundToInt(Settings.RuinCount * AreaScale * (0.6f + 0.1f * State.NeonLevel) * RuinDensityMultiplier);
	Counts.Wrecks = FMath::RoundToInt(Settings.WreckCount * AreaScale * (0.6f + 0.1f * State.Danger) * RuinDensityMultiplier);
	// Kamienie runiczne tylko tam, gdzie magia jest wyczuwalna.
	Counts.RuneStones = State.MagicLevel >= 2
		? FMath::RoundToInt(Settings.RuneStoneCount * (0.5f + 0.25f * State.MagicLevel) * RuneDensityMultiplier) : 0;
	// Szczeliny runiczne TYLKO w strefach sejsmicznych — regiony bezpieczne
	// (startowo Bielsko-Biała i Wrocław) nigdy ich nie dostają.
	Counts.SeismicCracks = State.SeismicActivity > 0
		? FMath::RoundToInt(Settings.SeismicCrackCount * (0.5f + 0.1f * State.SeismicActivity) * RuneDensityMultiplier) : 0;

	// Miasta i miasteczka: klastry budynków wokół POI Town (centrum
	// miasta gęściej niż miasteczka powiatowe — patrz GenerateRegion).
	Counts.TownBuildings = FMath::RoundToInt(Settings.TownBuildingCount * (0.7f + 0.1f * State.NeonLevel) * RuinDensityMultiplier);
	// Wraki przy drogach: podróż drogą ma swoje znaleziska i zagrożenia.
	Counts.RoadsideWrecks = FMath::RoundToInt(Settings.RoadsideWreckCount * (0.5f + 0.15f * State.Danger) * RuinDensityMultiplier);
	Counts.ViewpointRocks = Settings.ViewpointRockCount;

	Counts.Wolves = FMath::RoundToInt(Settings.WolfCount * 2.0f * (0.4f + 0.2f * State.Danger) * CreatureDensityMultiplier);

	// Golemy pilnują ruin — bez POI ruin nie ma golemów.
	bool bHasRuinsPOI = false;
	for (const FWorldPOI& POI : Definition.POIs)
	{
		bHasRuinsPOI |= POI.Type == EPOIType::Ruins;
	}
	Counts.Golems = bHasRuinsPOI ? FMath::RoundToInt(Settings.GolemCount * CreatureDensityMultiplier) : 0;
	if (Definition.Biome == EWorldBiome::PrimevalForest)
	{
		Counts.Golems += 2; // strażnicy Puszczy Białowieskiej
	}

	Counts.Fireflies = State.MagicLevel >= 2
		? FMath::RoundToInt(Settings.FireflyCount * (0.5f + 0.25f * State.MagicLevel) * CreatureDensityMultiplier) : 0;
	if (Definition.Biome == EWorldBiome::PrimevalForest || Definition.Biome == EWorldBiome::Lakes)
	{
		Counts.Fireflies = FMath::RoundToInt(Counts.Fireflies * 1.5f); // Mazury i puszcza świecą nocą
	}
	// Kruki runiczne: wybrzeże Gdańska i regiony o wysokiej magii.
	Counts.Crows = (Definition.Biome == EWorldBiome::Coast || Definition.Biome == EWorldBiome::Lakes || State.MagicLevel >= 4)
		? FMath::RoundToInt(Settings.CrowCount * CreatureDensityMultiplier) : 0;
	// Archipelag: wybrzeża wysp — plaże, klify, zatoki, wraki i porty.
	// Regiony śródlądowe wyspy (Katowice, Łódź, Kielce) mają mniej wybrzeża.
	Counts.CoastalRocks = Definition.bCoastal
		? FMath::RoundToInt(Settings.CoastalRockCount * AreaScale * RockDensityMultiplier) : 0;
	Counts.BeachWrecks = Definition.bCoastal
		? FMath::RoundToInt(Settings.BeachWreckCount * AreaScale * RuinDensityMultiplier) : 0;
	Counts.PortProps = Definition.bCoastal
		? FMath::RoundToInt(Settings.PortPropCount * RuinDensityMultiplier) : 0;

	return Counts;
}

bool AProceduralWorldGenerator::IsFarFromRoads(const FVector& Location) const
{
	if (UWorldMapSubsystem* WorldMap = GetWorldMap())
	{
		return WorldMap->GetDistanceToNearestRoad(Location) >= MinRoadDistance;
	}
	return true;
}

bool AProceduralWorldGenerator::FindRoadsidePoint(const FRegionDefinition& Definition, FRandomStream& Stream, FVector& OutLocation) const
{
	UWorldMapSubsystem* WorldMap = GetWorldMap();
	if (!WorldMap)
	{
		return false;
	}
	const TArray<FWorldRoad> Roads = WorldMap->GetRoadsFromRegion(Definition.Region);
	if (Roads.IsEmpty())
	{
		return false;
	}
	for (int32 Attempt = 0; Attempt < PlacementAttempts; ++Attempt)
	{
		const FWorldRoad& Road = Roads[Stream.RandRange(0, Roads.Num() - 1)];
		if (Road.Waypoints.Num() < 2)
		{
			continue;
		}
		const int32 Segment = Stream.RandRange(0, Road.Waypoints.Num() - 2);
		const FVector A = Road.Waypoints[Segment];
		const FVector B = Road.Waypoints[Segment + 1];
		const FVector OnRoad = FMath::Lerp(A, B, Stream.FRand());
		// Obok jezdni: 1200-2600 cm prostopadle od trasy.
		const FVector Direction = (B - A).GetSafeNormal2D();
		const FVector Perpendicular(-Direction.Y, Direction.X, 0.0f);
		const float Side = Stream.FRand() < 0.5f ? 1.0f : -1.0f;
		const FVector Candidate = OnRoad + Perpendicular * Side * Stream.FRandRange(1200.0f, 2600.0f);
		if (Candidate.X < Definition.Bounds.Min.X || Candidate.X > Definition.Bounds.Max.X
			|| Candidate.Y < Definition.Bounds.Min.Y || Candidate.Y > Definition.Bounds.Max.Y)
		{
			continue;
		}
		OutLocation = Candidate;
		return true;
	}
	return false;
}

bool AProceduralWorldGenerator::IsFarFromPOIs(const FRegionDefinition& Definition, const FVector& Location) const
{
	const float MinDistanceSq = MinPOIDistance * MinPOIDistance;
	for (const FWorldPOI& POI : Definition.POIs)
	{
		if (FVector::DistSquaredXY(Location, POI.Location) < MinDistanceSq)
		{
			return false;
		}
	}
	for (const FVector& SpawnPoint : Definition.SpawnPoints)
	{
		if (FVector::DistSquaredXY(Location, SpawnPoint) < MinDistanceSq)
		{
			return false;
		}
	}
	return true;
}

bool AProceduralWorldGenerator::FindPlacementPoint(const FRegionDefinition& Definition, FRandomStream& Stream,
	const TArray<FVector>& PlacedPoints, FVector& OutLocation) const
{
	UWorldMapSubsystem* WorldMap = GetWorldMap();
	const float MinSpacingSq = MinObjectSpacing * MinObjectSpacing;

	for (int32 Attempt = 0; Attempt < PlacementAttempts; ++Attempt)
	{
		const FVector Candidate = WorldMap
			? WorldMap->GetRandomPointInRegion(Definition.Region, Stream)
			: FVector(Stream.FRandRange(Definition.Bounds.Min.X, Definition.Bounds.Max.X),
				Stream.FRandRange(Definition.Bounds.Min.Y, Definition.Bounds.Max.Y), Definition.Center.Z);

		if (!IsFarFromPOIs(Definition, Candidate))
		{
			continue;
		}
		// Archipelag: obiekty lądowe nigdy nie spawnują się na morzu.
		if (WorldMap && !WorldMap->IsLocationOnLand(Candidate))
		{
			continue;
		}
		// Drogi zostają przejezdne: obiekty dziczy nie spawnują się na trasach.
		if (!IsFarFromRoads(Candidate))
		{
			continue;
		}
		bool bTooClose = false;
		for (const FVector& Placed : PlacedPoints)
		{
			if (FVector::DistSquaredXY(Candidate, Placed) < MinSpacingSq)
			{
				bTooClose = true;
				break;
			}
		}
		if (bTooClose)
		{
			continue;
		}
		OutLocation = Candidate;
		return true;
	}
	return false;
}

bool AProceduralWorldGenerator::FindPlacementNearPOI(const FRegionDefinition& Definition, const FWorldPOI& POI,
	float MinDistance, float MaxDistance, FRandomStream& Stream, FVector& OutLocation) const
{
	for (int32 Attempt = 0; Attempt < PlacementAttempts; ++Attempt)
	{
		const float Angle = Stream.FRandRange(0.0f, 2.0f * PI);
		const float Distance = Stream.FRandRange(MinDistance, MaxDistance);
		const FVector Candidate = POI.Location + FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.0f);

		if (Candidate.X < Definition.Bounds.Min.X || Candidate.X > Definition.Bounds.Max.X
			|| Candidate.Y < Definition.Bounds.Min.Y || Candidate.Y > Definition.Bounds.Max.Y)
		{
			continue;
		}
		if (!IsFarFromPOIs(Definition, Candidate))
		{
			continue;
		}
		OutLocation = Candidate;
		return true;
	}
	return false;
}

void AProceduralWorldGenerator::SnapToGround(FVector& Location, float FallbackZ) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		Location.Z = FallbackZ;
		return;
	}

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActors(TraceIgnoreActors);

	FHitResult Hit;
	const FVector TraceStart = Location + FVector(0.0f, 0.0f, GroundTraceHeight);
	const FVector TraceEnd = Location - FVector(0.0f, 0.0f, GroundTraceHeight);
	if (World->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, ECC_WorldStatic, QueryParams))
	{
		Location.Z = Hit.ImpactPoint.Z;
	}
	else
	{
		Location.Z = FallbackZ;
	}
}

AActor* AProceduralWorldGenerator::SpawnGeneratedActor(UClass* Class, ELastNeonRegion Region, const FVector& Location, float Yaw)
{
	UWorld* World = GetWorld();
	if (!World || !Class)
	{
		return nullptr;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	AActor* Actor = World->SpawnActor<AActor>(Class, Location, FRotator(0.0f, Yaw, 0.0f), SpawnParams);
	if (Actor)
	{
		ActiveRegionActors.FindOrAdd(Region).Add(Actor);
		TraceIgnoreActors.Add(Actor);
	}
	return Actor;
}

const TCHAR* AProceduralWorldGenerator::GetKindTag(EGeneratedKind Kind)
{
	switch (Kind)
	{
	case EGeneratedKind::Tree:			return TEXT("Tree");
	case EGeneratedKind::Rock:			return TEXT("Rock");
	case EGeneratedKind::Ruin:			return TEXT("Ruin");
	case EGeneratedKind::Wreck:			return TEXT("Wreck");
	case EGeneratedKind::RuneStone:		return TEXT("RuneStone");
	case EGeneratedKind::SeismicCrack:	return TEXT("SeismicCrack");
	case EGeneratedKind::TownBuilding:	return TEXT("TownBuilding");
	case EGeneratedKind::RoadsideWreck:	return TEXT("RoadsideWreck");
	case EGeneratedKind::ViewpointRock:	return TEXT("ViewpointRock");
	case EGeneratedKind::CoastalRock:	return TEXT("CoastalRock");
	case EGeneratedKind::BeachWreck:	return TEXT("BeachWreck");
	case EGeneratedKind::PortProp:		return TEXT("PortProp");
	default:							return TEXT("Generated");
	}
}

FString AProceduralWorldGenerator::MakeObjectId(ELastNeonRegion Region, int32 SlotIndex, EGeneratedKind Kind)
{
	return FString::Printf(TEXT("%s_%d_%s"), *GetLastNeonRegionTagName(Region).ToString(), SlotIndex, GetKindTag(Kind));
}

void AProceduralWorldGenerator::ConfigureDestructible(AActor* Actor, EGeneratedKind Kind, const FString& ObjectId)
{
	ADestructibleActor* Destructible = Cast<ADestructibleActor>(Actor);
	if (!Destructible || !Destructible->DestructionComponent)
	{
		return;
	}

	UDestructionComponent* Destruction = Destructible->DestructionComponent;
	switch (Kind)
	{
	case EGeneratedKind::Tree:
		Destruction->YieldResource = ELastNeonResource::Wood;
		Destruction->YieldAmount = 3;
		Destruction->MaxDurability = 60.0f;
		break;
	case EGeneratedKind::Rock:
		Destruction->YieldResource = ELastNeonResource::Stone;
		Destruction->YieldAmount = 3;
		Destruction->MaxDurability = 120.0f;
		break;
	case EGeneratedKind::Ruin:
		Destruction->YieldResource = ELastNeonResource::Scrap;
		Destruction->YieldAmount = 4;
		Destruction->MaxDurability = 200.0f;
		break;
	case EGeneratedKind::Wreck:
		Destruction->YieldResource = ELastNeonResource::Scrap;
		Destruction->YieldAmount = 5;
		Destruction->MaxDurability = 150.0f;
		break;
	case EGeneratedKind::RuneStone:
		Destruction->YieldResource = ELastNeonResource::RuneDust;
		Destruction->YieldAmount = 2;
		Destruction->MaxDurability = 100.0f;
		break;
	case EGeneratedKind::SeismicCrack:
		Destruction->YieldResource = ELastNeonResource::RuneDust;
		Destruction->YieldAmount = 3;
		Destruction->MaxDurability = 80.0f;
		break;
	case EGeneratedKind::TownBuilding:
		Destruction->YieldResource = ELastNeonResource::Scrap;
		Destruction->YieldAmount = 6;
		Destruction->MaxDurability = 260.0f;
		break;
	case EGeneratedKind::RoadsideWreck:
		Destruction->YieldResource = ELastNeonResource::Scrap;
		Destruction->YieldAmount = 5;
		Destruction->MaxDurability = 150.0f;
		break;
	case EGeneratedKind::ViewpointRock:
	case EGeneratedKind::CoastalRock:
		Destruction->YieldResource = ELastNeonResource::Stone;
		Destruction->YieldAmount = 4;
		Destruction->MaxDurability = 140.0f;
		break;
	case EGeneratedKind::BeachWreck:
		Destruction->YieldResource = ELastNeonResource::Scrap;
		Destruction->YieldAmount = 5;
		Destruction->MaxDurability = 160.0f;
		break;
	case EGeneratedKind::PortProp:
		Destruction->YieldResource = ELastNeonResource::Scrap;
		Destruction->YieldAmount = 2;
		Destruction->MaxDurability = 60.0f;
		break;
	}
	Destruction->Durability = Destruction->MaxDurability;
	Destruction->QuestTargetName = FName(GetKindTag(Kind));
	Destruction->OnObjectDestroyed.AddDynamic(this, &AProceduralWorldGenerator::HandleGeneratedObjectDestroyed);

	// Generator sam zarządza powrotem obiektów (DestroyedIds) — bez respawnu aktora.
	Destructible->RespawnSeconds = 0.0f;
	Destructible->Tags.Add(FName(GetKindTag(Kind)));

	GeneratedActorIds.Add(Destructible, ObjectId);
}

void AProceduralWorldGenerator::HandleGeneratedObjectDestroyed(AActor* DestroyedObject, AActor* Instigator)
{
	if (const FString* ObjectId = GeneratedActorIds.Find(TWeakObjectPtr<AActor>(DestroyedObject)))
	{
		DestroyedIds.Add(*ObjectId);
	}
}

void AProceduralWorldGenerator::SetDestroyedIds(const TArray<FString>& InDestroyedIds)
{
	DestroyedIds = TSet<FString>(InDestroyedIds);

	// Aktywne regiony regenerujemy od razu, żeby przywrócona lista
	// obowiązywała bez czekania na streaming.
	const TArray<ELastNeonRegion> RegionsToRegenerate = ActiveRegions.Array();
	for (const ELastNeonRegion Region : RegionsToRegenerate)
	{
		GenerateRegion(Region);
	}
}

void AProceduralWorldGenerator::GenerateRegion(ELastNeonRegion Region)
{
	UWorldMapSubsystem* WorldMap = GetWorldMap();
	if (!WorldMap)
	{
		return;
	}
	if (ActiveRegions.Contains(Region))
	{
		ClearRegion(Region);
	}

	const FRegionDefinition& Definition = WorldMap->GetRegionDefinitionRef(Region);
	const FNeonRegionState State = WorldMap->GetLiveRegionState(Region);
	const int32 Generation = GetWorldGeneration();
	const FEffectiveCounts Counts = ComputeCounts(Definition, State);

	// Determinizm: seed = WorldSeed + indeks regionu * 100003 + pokolenie NEON-a.
	FRandomStream Stream(WorldSeed + static_cast<int32>(Region) * 100003 + Generation);

	ActiveRegions.Add(Region);
	ActiveRegionGenerations.Add(Region, Generation);
	ActiveRegionActors.FindOrAdd(Region).Reset();

	// Trace do terenu ignoruje generator i wszystkie wygenerowane obiekty,
	// żeby obiekty nie lądowały na sobie nawzajem.
	TraceIgnoreActors.Reset();
	TraceIgnoreActors.Add(this);
	for (const TPair<ELastNeonRegion, TArray<TWeakObjectPtr<AActor>>>& Pair : ActiveRegionActors)
	{
		for (const TWeakObjectPtr<AActor>& WeakActor : Pair.Value)
		{
			if (AActor* Actor = WeakActor.Get())
			{
				TraceIgnoreActors.Add(Actor);
			}
		}
	}

	TArray<FVector> PlacedPoints;
	int32 SpawnedCount = 0;

	auto SpawnKind = [&](EGeneratedKind Kind, int32 Count, TSubclassOf<ADestructibleActor> Class)
	{
		for (int32 SlotIndex = 0; SlotIndex < Count; ++SlotIndex)
		{
			if (SpawnedCount >= MaxActorsPerRegion)
			{
				return;
			}
			FVector Location;
			if (!FindPlacementPoint(Definition, Stream, PlacedPoints, Location))
			{
				continue;
			}
			// Losowania obrotu i skali zawsze — także dla obiektów zniszczonych,
			// żeby strumień losowy był identyczny przy każdej regeneracji.
			const float Yaw = Stream.FRandRange(0.0f, 360.0f);
			const float Scale = (Kind == EGeneratedKind::Tree || Kind == EGeneratedKind::Rock)
				? Stream.FRandRange(0.8f, 1.3f) : 1.0f;
			// Zajęte miejsce liczy się do odstępów nawet po zniszczeniu obiektu.
			PlacedPoints.Add(Location);

			const FString ObjectId = MakeObjectId(Region, SlotIndex, Kind);
			if (DestroyedIds.Contains(ObjectId))
			{
				continue; // gracz zniszczył ten obiekt — nie wraca
			}

			SnapToGround(Location, Definition.Center.Z);
			UClass* SpawnClass = Class ? Class.Get() : ADestructibleActor::StaticClass();
			if (AActor* Actor = SpawnGeneratedActor(SpawnClass, Region, Location, Yaw))
			{
				Actor->SetActorScale3D(FVector(Scale));
				ConfigureDestructible(Actor, Kind, ObjectId);
				++SpawnedCount;
			}
		}
	};

	// Kolejność typów jest stała — od niej zależy determinizm strumienia.
	SpawnKind(EGeneratedKind::Tree, Counts.Trees, TreeClass);
	SpawnKind(EGeneratedKind::Rock, Counts.Rocks, RockClass);
	SpawnKind(EGeneratedKind::Ruin, Counts.Ruins, RuinClass);
	SpawnKind(EGeneratedKind::Wreck, Counts.Wrecks, WreckClass);
	SpawnKind(EGeneratedKind::RuneStone, Counts.RuneStones, RuneStoneClass);
	SpawnKind(EGeneratedKind::SeismicCrack, Counts.SeismicCracks, RuneStoneClass);
	// Wybrzeże wyspy: plaże, klify i wraki (klasy nadpisywalne w Blueprintach).
	SpawnKind(EGeneratedKind::CoastalRock, Counts.CoastalRocks, CoastalRockClass ? CoastalRockClass : RockClass);
	SpawnKind(EGeneratedKind::BeachWreck, Counts.BeachWrecks, BeachWreckClass ? BeachWreckClass : WreckClass);
	SpawnKind(EGeneratedKind::PortProp, Counts.PortProps, PortPropClass ? PortPropClass : WreckClass);

	// --- Miasta i miasteczka: klastry budynków wokół POI Town/Village ---
	// Centrum miasta (POI Town w środku regionu) jest gęstsze niż
	// miasteczka powiatowe i wioski — ciągły świat: miasta, prowincja, dzicz.
	{
		TArray<FWorldPOI> TownPOIs;
		for (const FWorldPOI& POI : Definition.POIs)
		{
			if (POI.Type == EPOIType::Town || POI.Type == EPOIType::Village)
			{
				TownPOIs.Add(POI);
			}
		}
		int32 TownSlot = 0;
		for (const FWorldPOI& TownPOI : TownPOIs)
		{
			const bool bCityCenter = TownPOI.Name.ToString().StartsWith(TEXT("City_"));
			const int32 BuildingsHere = bCityCenter
				? Counts.TownBuildings
				: FMath::Max(4, Counts.TownBuildings / 3);
			const float ClusterRadius = bCityCenter ? 9000.0f : 4500.0f;
			for (int32 Index = 0; Index < BuildingsHere && SpawnedCount < MaxActorsPerRegion; ++Index, ++TownSlot)
			{
				FVector Location;
				if (!FindPlacementNearPOI(Definition, TownPOI, 1800.0f, ClusterRadius, Stream, Location))
				{
					continue;
				}
				const float Yaw = Stream.FRandRange(0.0f, 360.0f);
				PlacedPoints.Add(Location);
				const FString ObjectId = MakeObjectId(Region, TownSlot, EGeneratedKind::TownBuilding);
				if (DestroyedIds.Contains(ObjectId))
				{
					continue;
				}
				SnapToGround(Location, Definition.Center.Z);
				if (AActor* Actor = SpawnGeneratedActor(RuinClass.Get(), Region, Location, Yaw))
				{
					ConfigureDestructible(Actor, EGeneratedKind::TownBuilding, ObjectId);
					++SpawnedCount;
				}
			}
		}
	}

	// --- Wraki przy drogach regionu ---
	for (int32 Index = 0; Index < Counts.RoadsideWrecks && SpawnedCount < MaxActorsPerRegion; ++Index)
	{
		FVector Location;
		if (!FindRoadsidePoint(Definition, Stream, Location))
		{
			continue;
		}
		const float Yaw = Stream.FRandRange(0.0f, 360.0f);
		PlacedPoints.Add(Location);
		const FString ObjectId = MakeObjectId(Region, Index, EGeneratedKind::RoadsideWreck);
		if (DestroyedIds.Contains(ObjectId))
		{
			continue;
		}
		SnapToGround(Location, Definition.Center.Z);
		if (AActor* Actor = SpawnGeneratedActor(WreckClass.Get(), Region, Location, Yaw))
		{
			ConfigureDestructible(Actor, EGeneratedKind::RoadsideWreck, ObjectId);
			++SpawnedCount;
		}
	}

	// --- Punkty widokowe: skały i ruiny z widokiem na region ---
	{
		int32 ViewpointSlot = 0;
		for (const FWorldPOI& POI : Definition.POIs)
		{
			if (POI.Type != EPOIType::Viewpoint)
			{
				continue;
			}
			for (int32 Index = 0; Index < Counts.ViewpointRocks && SpawnedCount < MaxActorsPerRegion; ++Index, ++ViewpointSlot)
			{
				FVector Location;
				if (!FindPlacementNearPOI(Definition, POI, 1600.0f, 3200.0f, Stream, Location))
				{
					continue;
				}
				const float Yaw = Stream.FRandRange(0.0f, 360.0f);
				PlacedPoints.Add(Location);
				const FString ObjectId = MakeObjectId(Region, ViewpointSlot, EGeneratedKind::ViewpointRock);
				if (DestroyedIds.Contains(ObjectId))
				{
					continue;
				}
				SnapToGround(Location, Definition.Center.Z);
				if (AActor* Actor = SpawnGeneratedActor(RockClass.Get(), Region, Location, Yaw))
				{
					ConfigureDestructible(Actor, EGeneratedKind::ViewpointRock, ObjectId);
					++SpawnedCount;
				}
			}
		}
	}

	// --- Stworzenia ---
	auto FindCreaturePoint = [&](FVector& OutLocation)
	{
		for (int32 Attempt = 0; Attempt < PlacementAttempts; ++Attempt)
		{
			const FVector Candidate = WorldMap->GetRandomPointInRegion(Region, Stream);
			if (IsFarFromPOIs(Definition, Candidate))
			{
				OutLocation = Candidate;
				return true;
			}
		}
		return false;
	};

	// Neonowe wilki: watahy po 3 wokół wspólnego punktu.
	{
		FVector PackAnchor = Definition.Center;
		for (int32 Index = 0; Index < Counts.Wolves && SpawnedCount < MaxActorsPerRegion; ++Index)
		{
			FVector Location;
			if (Index % 3 == 0)
			{
				if (!FindCreaturePoint(PackAnchor))
				{
					continue;
				}
				Location = PackAnchor;
			}
			else
			{
				Location = PackAnchor + FVector(Stream.FRandRange(-600.0f, 600.0f), Stream.FRandRange(-600.0f, 600.0f), 0.0f);
				Location.X = FMath::Clamp(Location.X, Definition.Bounds.Min.X, Definition.Bounds.Max.X);
				Location.Y = FMath::Clamp(Location.Y, Definition.Bounds.Min.Y, Definition.Bounds.Max.Y);
			}
			SnapToGround(Location, Definition.Center.Z);
			Location.Z += 90.0f; // wysokość kapsuły postaci
			if (SpawnGeneratedActor(WolfClass.Get(), Region, Location, Stream.FRandRange(0.0f, 360.0f)))
			{
				++SpawnedCount;
			}
		}
	}

	// Rdzawe golemy: strażnicy przy POI ruin.
	{
		TArray<FWorldPOI> RuinsPOIs;
		for (const FWorldPOI& POI : Definition.POIs)
		{
			if (POI.Type == EPOIType::Ruins)
			{
				RuinsPOIs.Add(POI);
			}
		}
		for (int32 Index = 0; Index < Counts.Golems && SpawnedCount < MaxActorsPerRegion; ++Index)
		{
			FVector Location;
			bool bPlaced = false;
			if (!RuinsPOIs.IsEmpty())
			{
				bPlaced = FindPlacementNearPOI(Definition, RuinsPOIs[Index % RuinsPOIs.Num()], 2000.0f, 3500.0f, Stream, Location);
			}
			if (!bPlaced && !FindCreaturePoint(Location))
			{
				continue;
			}
			SnapToGround(Location, Definition.Center.Z);
			Location.Z += 150.0f;
			if (AActor* Actor = SpawnGeneratedActor(GolemClass.Get(), Region, Location, Stream.FRandRange(0.0f, 360.0f)))
			{
				if (ARustGolemCharacter* Golem = Cast<ARustGolemCharacter>(Actor))
				{
					Golem->Region = Region;
				}
				++SpawnedCount;
			}
		}
	}

	// Świetliki runiczne: przy kręgu runicznym albo losowo; unoszą się nad ziemią.
	{
		const FWorldPOI* RuneCircle = nullptr;
		for (const FWorldPOI& POI : Definition.POIs)
		{
			// Świetliki krążą przy kręgach runicznych i brzegach jezior.
			if (POI.Type == EPOIType::RuneCircle || POI.Type == EPOIType::LakeShore)
			{
				RuneCircle = &POI;
				break;
			}
		}
		for (int32 Index = 0; Index < Counts.Fireflies && SpawnedCount < MaxActorsPerRegion; ++Index)
		{
			FVector Location;
			bool bPlaced = false;
			if (RuneCircle)
			{
				bPlaced = FindPlacementNearPOI(Definition, *RuneCircle, 1600.0f, 2800.0f, Stream, Location);
			}
			if (!bPlaced && !FindCreaturePoint(Location))
			{
				continue;
			}
			SnapToGround(Location, Definition.Center.Z);
			Location.Z += 250.0f;
			if (SpawnGeneratedActor(FireflyClass.Get(), Region, Location, Stream.FRandRange(0.0f, 360.0f)))
			{
				++SpawnedCount;
			}
		}
	}

	// Kruki runiczne: latają wysoko nad regionem; jako jedyne stworzenia
	// mogą przelatywać nad morzem między wyspami (migracja lotem).
	for (int32 Index = 0; Index < Counts.Crows && SpawnedCount < MaxActorsPerRegion; ++Index)
	{
		FVector Location;
		if (!FindCreaturePoint(Location))
		{
			continue;
		}
		SnapToGround(Location, Definition.Center.Z);
		Location.Z += 1500.0f;
		if (SpawnGeneratedActor(CrowClass.Get(), Region, Location, Stream.FRandRange(0.0f, 360.0f)))
		{
			++SpawnedCount;
		}
	}
}

void AProceduralWorldGenerator::ClearRegion(ELastNeonRegion Region)
{
	if (TArray<TWeakObjectPtr<AActor>>* Actors = ActiveRegionActors.Find(Region))
	{
		for (const TWeakObjectPtr<AActor>& WeakActor : *Actors)
		{
			if (AActor* Actor = WeakActor.Get())
			{
				Actor->Destroy();
			}
		}
		Actors->Reset();
	}

	// Porządek w mapie ID: usuń wpisy zniszczonych aktorów.
	for (auto It = GeneratedActorIds.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}

	ActiveRegions.Remove(Region);
	ActiveRegionGenerations.Remove(Region);
}

void AProceduralWorldGenerator::UpdateActiveRegions()
{
	UWorldMapSubsystem* WorldMap = GetWorldMap();
	if (!WorldMap)
	{
		return;
	}

	// Zestaw docelowy: region gracza + sąsiedzi do ActiveRegionRadius kroków.
	// Sąsiedztwa są wyspowe (BuildSeaNetwork): streaming per wyspa, morze
	// nie aktywuje regionów lądowych drugiej strony cieśniny.
	TSet<ELastNeonRegion> DesiredRegions;
	DesiredRegions.Add(WorldMap->GetCurrentPlayerRegion());
	TArray<ELastNeonRegion> Frontier = { WorldMap->GetCurrentPlayerRegion() };
	for (int32 Step = 0; Step < ActiveRegionRadius; ++Step)
	{
		TArray<ELastNeonRegion> NextFrontier;
		for (const ELastNeonRegion Region : Frontier)
		{
			for (const ELastNeonRegion Neighbor : WorldMap->GetNeighborRegions(Region))
			{
				if (!DesiredRegions.Contains(Neighbor))
				{
					DesiredRegions.Add(Neighbor);
					NextFrontier.Add(Neighbor);
				}
			}
		}
		Frontier = NextFrontier;
	}

	// Dezaktywacja regionów spoza zestawu.
	const TArray<ELastNeonRegion> CurrentlyActive = ActiveRegions.Array();
	for (const ELastNeonRegion Region : CurrentlyActive)
	{
		if (!DesiredRegions.Contains(Region))
		{
			ClearRegion(Region);
		}
	}

	// Aktywacja nowych i regeneracja po zmianie pokolenia świata NEON-a.
	const int32 Generation = GetWorldGeneration();
	for (const ELastNeonRegion Region : DesiredRegions)
	{
		const int32* ActiveGeneration = ActiveRegionGenerations.Find(Region);
		if (!ActiveRegions.Contains(Region) || !ActiveGeneration || *ActiveGeneration != Generation)
		{
			GenerateRegion(Region);
		}
	}
}

void AProceduralWorldGenerator::HandlePlayerRegionChanged(ELastNeonRegion OldRegion, ELastNeonRegion NewRegion)
{
	UpdateActiveRegions();
}
