#include "QPY/SpatialProgramSubsystem.h"
#include "QPY/QPYNodeActor.h"
#include "QPY/QPYEdgeActor.h"
#include "NeonWorldSubsystem.h"
#include "QBRAIN/QBRAINSubsystem.h"
#include "World/WorldMapSubsystem.h"
#include "PlayerAccountSubsystem.h"
#include "FateComponent.h"
#include "QuestComponent.h"
#include "Seismic/SeismicSubsystem.h"
#include "HttpModule.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "Engine/World.h"

namespace
{
	constexpr float MetersToCm = 100.0f;
	constexpr float WorldHalfSizeCm = 375000.0f;

	bool IsAlwaysSeismicSafe(ELastNeonRegion Region)
	{
		return Region == ELastNeonRegion::BielskoBiala || Region == ELastNeonRegion::Wroclaw;
	}

	FString JsonString(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field, const FString& Default = FString())
	{
		FString Value;
		return Object.IsValid() && Object->TryGetStringField(Field, Value) ? Value : Default;
	}

	double JsonNumber(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field, double Default = 0.0)
	{
		double Value = Default;
		return Object.IsValid() && Object->TryGetNumberField(Field, Value) ? Value : Default;
	}

	bool JsonBool(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field, bool Default = false)
	{
		bool Value = Default;
		return Object.IsValid() && Object->TryGetBoolField(Field, Value) ? Value : Default;
	}
}

void USpatialProgramSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (!NodeActorClass)
	{
		NodeActorClass = AQPYNodeActor::StaticClass();
	}
	if (!EdgeActorClass)
	{
		EdgeActorClass = AQPYEdgeActor::StaticClass();
	}

	BuildLocalProgram();
	RecalculateConflicts();
	RebuildVisualization();

	if (UNeonWorldSubsystem* Neon = GetNeon())
	{
		Neon->OnWorldEvent.AddDynamic(this, &USpatialProgramSubsystem::HandleNeonWorldEvent);
		bNeonBound = true;
	}
	if (UQBRAINSubsystem* QBRAIN = GetQBRAIN())
	{
		QBRAIN->OnForecastUpdated.AddDynamic(this, &USpatialProgramSubsystem::HandleQBRAINForecastUpdated);
		QBRAIN->OnProjectionUpdated.AddDynamic(this, &USpatialProgramSubsystem::HandleQBRAINProjectionUpdated);
		bQBRAINBound = true;
		// QPY potrzebuje czwartej współrzędnej t od startu świata.
		QBRAIN->RequestForecast(5, 7);
	}

	RequestProgramFromCore();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			PlayerEvaluationTimer, this, &USpatialProgramSubsystem::PlayerEvaluationTick,
			FMath::Max(1.0f, PlayerEvaluationInterval), true, 2.0f);
	}
}

void USpatialProgramSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PlayerEvaluationTimer);
	}
	if (UNeonWorldSubsystem* Neon = GetNeon())
	{
		Neon->OnWorldEvent.RemoveDynamic(this, &USpatialProgramSubsystem::HandleNeonWorldEvent);
	}
	if (UQBRAINSubsystem* QBRAIN = GetQBRAIN())
	{
		QBRAIN->OnForecastUpdated.RemoveDynamic(this, &USpatialProgramSubsystem::HandleQBRAINForecastUpdated);
		QBRAIN->OnProjectionUpdated.RemoveDynamic(this, &USpatialProgramSubsystem::HandleQBRAINProjectionUpdated);
	}
	DestroyVisualization();
	Super::Deinitialize();
}

UNeonWorldSubsystem* USpatialProgramSubsystem::GetNeon() const
{
	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GameInstance = World->GetGameInstance())
		{
			return GameInstance->GetSubsystem<UNeonWorldSubsystem>();
		}
	}
	return nullptr;
}

UQBRAINSubsystem* USpatialProgramSubsystem::GetQBRAIN() const
{
	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GameInstance = World->GetGameInstance())
		{
			return GameInstance->GetSubsystem<UQBRAINSubsystem>();
		}
	}
	return nullptr;
}

UWorldMapSubsystem* USpatialProgramSubsystem::GetWorldMap() const
{
	return GetWorld() ? GetWorld()->GetSubsystem<UWorldMapSubsystem>() : nullptr;
}

FString USpatialProgramSubsystem::GetCoreEndpoint() const
{
	if (UNeonWorldSubsystem* Neon = GetNeon())
	{
		return Neon->NeonCoreEndpoint;
	}
	return FString();
}

bool USpatialProgramSubsystem::IsAdminPlayer() const
{
	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GameInstance = World->GetGameInstance())
		{
			if (UPlayerAccountSubsystem* Accounts = GameInstance->GetSubsystem<UPlayerAccountSubsystem>())
			{
				return Accounts->IsAdmin();
			}
		}
	}
	return false;
}

FVector USpatialProgramSubsystem::RegionCenterCm(ELastNeonRegion Region) const
{
	if (UWorldMapSubsystem* WorldMap = GetWorldMap())
	{
		return WorldMap->GetRegionCenter(Region);
	}
	return FVector::ZeroVector;
}

FVector USpatialProgramSubsystem::NeonHouseCm() const
{
	// Dom NEON-a: Bielsko-Biała, przesunięcie zgodne z rdzeniem QPY
	// (środek regionu + 450 m X, +600 m Y, +120 m Z).
	return RegionCenterCm(ELastNeonRegion::BielskoBiala) + FVector(45000.0f, 60000.0f, 12000.0f);
}

void USpatialProgramSubsystem::AddProgram(FName Id, const FString& Name, EQPYDomain Domain, const FString& Description)
{
	FQPYProgram Program;
	Program.Id = Id;
	Program.Name = Name;
	Program.Domain = Domain;
	Program.Description = Description;
	Programs.Add(Program);
}

void USpatialProgramSubsystem::AddNode(const FQPYNode& Node)
{
	Nodes.Add(Node);
}

void USpatialProgramSubsystem::AddEdge(FName Id, FName ProgramId, FName FromNode, FName ToNode, EQPYEdgeType Type, float Weight)
{
	FQPYEdge Edge;
	Edge.Id = Id;
	Edge.ProgramId = ProgramId;
	Edge.FromNode = FromNode;
	Edge.ToNode = ToNode;
	Edge.Type = Type;
	Edge.Weight = Weight;
	Edges.Add(Edge);
}

void USpatialProgramSubsystem::BuildLocalProgram()
{
	Programs.Reset();
	Nodes.Reset();
	Edges.Reset();
	bProgramFromCore = false;

	AddProgram(TEXT("seismic_program"), TEXT("Program sejsmiczny NEON-a"), EQPYDomain::Seismic,
		TEXT("Pola sejsmiczne tylko nad regionami sejsmicznymi; pola ochronne nad regionami bezpiecznymi."));
	AddProgram(TEXT("migration_program"), TEXT("Program migracji stworzeń"), EQPYDomain::Migration,
		TEXT("Ścieżki geometryczne migracji wilków, kruków, świetlików i golemów."));
	AddProgram(TEXT("fate_program"), TEXT("Program losu"), EQPYDomain::Fate,
		TEXT("Struktura węzłów przy Domu NEON-a: czyny gracza prowadzą do zadań losu."));
	AddProgram(TEXT("weather_program"), TEXT("Program pogody"), EQPYDomain::Weather,
		TEXT("Pola pogodowe regionów zasilane prognozą Q-BRAIN 4D."));
	AddProgram(TEXT("qbrain_time_program"), TEXT("Program czasu Q-BRAIN"), EQPYDomain::QBRAINTime,
		TEXT("Oś czasu, projekcje i bramka decyzyjna NEON-a w zmiennej czasu t."));

	auto MakeNode = [](FName Id, FName ProgramId, const FString& Name, EQPYNodeType Type, EQPYDomain Domain,
		const FVector& Position, ELastNeonRegion Region, float RadiusCm, int32 Priority, const FString& Command)
	{
		FQPYNode Node;
		Node.Id = Id;
		Node.ProgramId = ProgramId;
		Node.Name = Name;
		Node.Type = Type;
		Node.Domain = Domain;
		Node.PositionCm = Position;
		Node.Region = Region;
		Node.FieldRadiusCm = RadiusCm;
		Node.Priority = Priority;
		Node.Command = Command;
		Node.TimeWindow.GenerationFrom = 0;
		Node.TimeWindow.ProjectionHorizonGenerations = 5;
		return Node;
	};

	// --- Program sejsmiczny: pola tylko nad regionami sejsmicznymi ---
	const TArray<TPair<ELastNeonRegion, float>> SeismicFields = {
		{ ELastNeonRegion::Krakow, 1.15f },
		{ ELastNeonRegion::Warszawa, 1.23f },
		{ ELastNeonRegion::Gdansk, 1.07f },
		{ ELastNeonRegion::Katowice, 1.07f },
		{ ELastNeonRegion::Rzeszow, 0.91f }
	};
	for (const TPair<ELastNeonRegion, float>& Field : SeismicFields)
	{
		const ELastNeonRegion Region = Field.Key;
		const FString RegionName = RegionToName(Region);
		const FVector Center = RegionCenterCm(Region) + FVector(0.0f, 0.0f, 12000.0f);

		FQPYNode Sensor = MakeNode(
			FName(*(TEXT("seismic_sensor_") + RegionName.ToLower())), TEXT("seismic_program"),
			FString::Printf(TEXT("Sensor sejsmiczny: %s"), *GetLastNeonRegionDisplayName(Region)),
			EQPYNodeType::Sensor, EQPYDomain::Seismic, Center, Region, 75000.0f, 60, TEXT("ObserveSeismicRisk"));
		Sensor.NumericParameters.Add(TEXT("seismic_activity_gt"), 0.0f);
		AddNode(Sensor);

		FQPYNode SeismicField = MakeNode(
			FName(*(TEXT("seismic_field_") + RegionName.ToLower())), TEXT("seismic_program"),
			FString::Printf(TEXT("Pole sejsmiczne: %s"), *GetLastNeonRegionDisplayName(Region)),
			EQPYNodeType::Field, EQPYDomain::Seismic, Center, Region, 75000.0f, 70, TEXT("ApplySeismicRiskModifier"));
		SeismicField.RiskModifier = Field.Value;
		SeismicField.bDestructive = true;
		SeismicField.NumericParameters.Add(TEXT("seismic_activity_gt"), 0.0f);
		AddNode(SeismicField);

		AddEdge(FName(*(TEXT("edge_sensor_field_") + RegionName.ToLower())), TEXT("seismic_program"),
			Sensor.Id, SeismicField.Id, EQPYEdgeType::DataFlow);
		AddEdge(FName(*(TEXT("edge_field_strong_gate_") + RegionName.ToLower())), TEXT("seismic_program"),
			SeismicField.Id, TEXT("seismic_strong_quake_gate"), EQPYEdgeType::DecisionFlow);
		AddEdge(FName(*(TEXT("edge_field_rescue_gate_") + RegionName.ToLower())), TEXT("seismic_program"),
			SeismicField.Id, TEXT("seismic_rescue_quest_gate"), EQPYEdgeType::DecisionFlow);
	}

	for (const ELastNeonRegion SafeRegion : { ELastNeonRegion::BielskoBiala, ELastNeonRegion::Wroclaw })
	{
		FQPYNode Guard = MakeNode(
			FName(*(TEXT("seismic_guard_") + RegionToName(SafeRegion).ToLower())), TEXT("seismic_program"),
			FString::Printf(TEXT("Pole ochronne: %s"), *GetLastNeonRegionDisplayName(SafeRegion)),
			EQPYNodeType::SafetyGuard, EQPYDomain::Seismic,
			RegionCenterCm(SafeRegion) + FVector(0.0f, 0.0f, 12000.0f), SafeRegion, 110000.0f, 100,
			TEXT("ForbidSeismicDestruction"));
		Guard.bSafetyGuard = true;
		Guard.RiskModifier = 0.0f;
		Guard.NumericParameters.Add(TEXT("always_safe"), 1.0f);
		AddNode(Guard);
	}

	FQPYNode StrongGate = MakeNode(TEXT("seismic_strong_quake_gate"), TEXT("seismic_program"),
		TEXT("Bramka silnych wstrząsów"), EQPYNodeType::Gate, EQPYDomain::Seismic,
		NeonHouseCm() + FVector(0.0f, -18000.0f, 6000.0f), ELastNeonRegion::BielskoBiala,
		55000.0f, 90, TEXT("GateStrongEarthquakes"));
	StrongGate.NumericParameters.Add(TEXT("qbrain_projection_required"), 1.0f);
	StrongGate.NumericParameters.Add(TEXT("strong_magnitude_threshold"), 6.0f);
	StrongGate.NumericParameters.Add(TEXT("strong_min_activity"), 5.0f);
	AddNode(StrongGate);

	FQPYNode RescueGate = MakeNode(TEXT("seismic_rescue_quest_gate"), TEXT("seismic_program"),
		TEXT("Bramka zadania ratunkowego"), EQPYNodeType::Quest, EQPYDomain::Seismic,
		NeonHouseCm() + FVector(0.0f, 18000.0f, 6000.0f), ELastNeonRegion::BielskoBiala,
		55000.0f, 85, TEXT("OfferQuest"));
	RescueGate.QuestId = TEXT("Seismic_RescueSurvivors");
	RescueGate.NumericParameters.Add(TEXT("event_seismic"), 1.0f);
	RescueGate.NumericParameters.Add(TEXT("min_magnitude"), 5.0f);
	AddNode(RescueGate);
	AddEdge(TEXT("edge_strong_rescue"), TEXT("seismic_program"),
		TEXT("seismic_strong_quake_gate"), TEXT("seismic_rescue_quest_gate"), EQPYEdgeType::DecisionFlow);

	// --- Program migracji: ścieżki geometryczne gatunków ---
	FQPYNode WolfPath = MakeNode(TEXT("wolf_migration_path"), TEXT("migration_program"),
		TEXT("Ścieżka migracji neonowych wilków"), EQPYNodeType::Path, EQPYDomain::Migration,
		RegionCenterCm(ELastNeonRegion::Wroclaw) + FVector(0.0f, 0.0f, 4000.0f), ELastNeonRegion::Wroclaw,
		26000.0f, 65, TEXT("FollowMigrationPath"));
	WolfPath.FieldShape = EQPYFieldShape::PathCorridor;
	WolfPath.SpeciesName = TEXT("Neonowy wilk");
	WolfPath.WaypointsCm = {
		RegionCenterCm(ELastNeonRegion::Wroclaw) + FVector(0.0f, 0.0f, 4000.0f),
		RegionCenterCm(ELastNeonRegion::Poznan) + FVector(0.0f, 0.0f, 4000.0f),
		RegionCenterCm(ELastNeonRegion::Bydgoszcz) + FVector(0.0f, 0.0f, 4000.0f),
		RegionCenterCm(ELastNeonRegion::Gdansk) + FVector(0.0f, 0.0f, 4000.0f)
	};
	WolfPath.TextParameters.Add(TEXT("event_title"), TEXT("Migracja stworzeń"));
	AddNode(WolfPath);

	FQPYNode WolfField = MakeNode(TEXT("wolf_pack_field_wroclaw"), TEXT("migration_program"),
		TEXT("Pole stada wilków: Wrocław"), EQPYNodeType::Field, EQPYDomain::Migration,
		RegionCenterCm(ELastNeonRegion::Wroclaw) + FVector(0.0f, 0.0f, 4000.0f), ELastNeonRegion::Wroclaw,
		60000.0f, 55, TEXT("SetCreatureActivity"));
	WolfField.SpeciesName = TEXT("Neonowy wilk");
	WolfField.Weight = 1.15f;
	AddNode(WolfField);
	AddEdge(TEXT("edge_wolf_field_path"), TEXT("migration_program"),
		TEXT("wolf_pack_field_wroclaw"), TEXT("wolf_migration_path"), EQPYEdgeType::Path);

	FQPYNode CrowPath = MakeNode(TEXT("crow_scout_path"), TEXT("migration_program"),
		TEXT("Ścieżka zwiadu kruków runicznych"), EQPYNodeType::Path, EQPYDomain::Migration,
		RegionCenterCm(ELastNeonRegion::Gdansk) + FVector(0.0f, 0.0f, 22000.0f), ELastNeonRegion::Gdansk,
		32000.0f, 60, TEXT("FollowMigrationPath"));
	CrowPath.FieldShape = EQPYFieldShape::PathCorridor;
	CrowPath.SpeciesName = TEXT("Kruk runiczny");
	CrowPath.WaypointsCm = {
		RegionCenterCm(ELastNeonRegion::Gdansk) + FVector(0.0f, 0.0f, 22000.0f),
		RegionCenterCm(ELastNeonRegion::Olsztyn) + FVector(0.0f, 0.0f, 22000.0f),
		RegionCenterCm(ELastNeonRegion::Bialystok) + FVector(0.0f, 0.0f, 22000.0f)
	};
	AddNode(CrowPath);

	FQPYNode FireflyField = MakeNode(TEXT("firefly_magic_field_olsztyn"), TEXT("migration_program"),
		TEXT("Pole magiczne świetlików: Olsztyn"), EQPYNodeType::Field, EQPYDomain::Migration,
		RegionCenterCm(ELastNeonRegion::Olsztyn) + FVector(0.0f, 0.0f, 6000.0f), ELastNeonRegion::Olsztyn,
		65000.0f, 50, TEXT("SetCreatureActivity"));
	FireflyField.SpeciesName = TEXT("Świetlik runiczny");
	FireflyField.Weight = 1.3f;
	FireflyField.NumericParameters.Add(TEXT("magic_level_gte"), 3.0f);
	AddNode(FireflyField);

	FQPYNode GolemField = MakeNode(TEXT("golem_guardian_field_bialystok"), TEXT("migration_program"),
		TEXT("Pole strażnicze golemów: Puszcza Białowieska"), EQPYNodeType::Field, EQPYDomain::Migration,
		RegionCenterCm(ELastNeonRegion::Bialystok) + FVector(0.0f, 0.0f, 8000.0f), ELastNeonRegion::Bialystok,
		70000.0f, 55, TEXT("GuardTerritory"));
	GolemField.SpeciesName = TEXT("Rdzawy golem");
	GolemField.NumericParameters.Add(TEXT("vegetation_gte"), 4.0f);
	AddNode(GolemField);

	// --- Program losu przy Domu NEON-a ---
	const FVector FateOrigin = NeonHouseCm();
	FQPYNode DeedSensor = MakeNode(TEXT("fate_deed_sensor"), TEXT("fate_program"),
		TEXT("Sensor czynów przy Domu NEON-a"), EQPYNodeType::Sensor, EQPYDomain::Fate,
		FateOrigin, ELastNeonRegion::BielskoBiala, 50000.0f, 80, TEXT("ObserveDeed"));
	DeedSensor.NumericParameters.Add(TEXT("requires_deed_context"), 1.0f);
	AddNode(DeedSensor);

	struct FFateNodeSpec { const TCHAR* Id; const TCHAR* Name; FVector Offset; EFatePath Path; const TCHAR* QuestId; };
	const FFateNodeSpec FateSpecs[] = {
		{ TEXT("fate_pure_path"), TEXT("Ścieżka czysta"), FVector(-30000.0f, -35000.0f, 10000.0f), EFatePath::Pure, TEXT("Fate_Pure_Guardian") },
		{ TEXT("fate_neutral_path"), TEXT("Ścieżka neutralna"), FVector(0.0f, 5000.0f, 10000.0f), EFatePath::Neutral, TEXT("Fate_Neutral_Path") },
		{ TEXT("fate_guilty_path"), TEXT("Ścieżka winna i odkupienie"), FVector(25000.0f, -35000.0f, 10000.0f), EFatePath::Guilty, TEXT("Fate_Guilty_Redemption") }
	};
	for (const FFateNodeSpec& Spec : FateSpecs)
	{
		FQPYNode PathNode = MakeNode(FName(Spec.Id), TEXT("fate_program"), Spec.Name,
			EQPYNodeType::Rule, EQPYDomain::Fate, FateOrigin + Spec.Offset,
			ELastNeonRegion::BielskoBiala, 16000.0f, 75, TEXT("OfferQuest"));
		PathNode.bHasFatePath = true;
		PathNode.FatePath = Spec.Path;
		PathNode.QuestId = FName(Spec.QuestId);
		AddNode(PathNode);
		AddEdge(FName(*(TEXT("edge_deed_") + FString(Spec.Id))), TEXT("fate_program"),
			TEXT("fate_deed_sensor"), PathNode.Id, EQPYEdgeType::DecisionFlow);
		AddEdge(FName(*(TEXT("edge_") + FString(Spec.Id) + TEXT("_gate"))), TEXT("fate_program"),
			PathNode.Id, TEXT("fate_quest_gate"), EQPYEdgeType::DecisionFlow);
	}

	FQPYNode FateGate = MakeNode(TEXT("fate_quest_gate"), TEXT("fate_program"),
		TEXT("Bramka zadania losu"), EQPYNodeType::Gate, EQPYDomain::Fate,
		FateOrigin + FVector(0.0f, 18000.0f, 14000.0f), ELastNeonRegion::BielskoBiala,
		55000.0f, 90, TEXT("ResolveFateQuest"));
	FateGate.NumericParameters.Add(TEXT("qbrain_projection_required"), 1.0f);
	AddNode(FateGate);

	// --- Program pogody ---
	FQPYNode WeatherForecast = MakeNode(TEXT("weather_forecast_node"), TEXT("weather_program"),
		TEXT("Węzeł prognozy pogody Q-BRAIN"), EQPYNodeType::Forecast, EQPYDomain::Weather,
		NeonHouseCm() + FVector(-18000.0f, 0.0f, 9000.0f), ELastNeonRegion::BielskoBiala,
		65000.0f, 70, TEXT("ApplyForecastWeights"));
	WeatherForecast.TimeWindow.bRequiresQBRAINForecast = true;
	AddNode(WeatherForecast);

	struct FWeatherSpec { const TCHAR* Id; ELastNeonRegion Region; const TCHAR* Weather; float Weight; };
	const FWeatherSpec WeatherSpecs[] = {
		{ TEXT("weather_storm_field_gdansk"), ELastNeonRegion::Gdansk, TEXT("NeonStorm"), 1.35f },
		{ TEXT("weather_snow_field_bielsko"), ELastNeonRegion::BielskoBiala, TEXT("Snow"), 1.25f },
		{ TEXT("weather_snow_field_rzeszow"), ELastNeonRegion::Rzeszow, TEXT("Snow"), 1.2f },
		{ TEXT("weather_rain_field_poznan"), ELastNeonRegion::Poznan, TEXT("Rain"), 1.2f },
		{ TEXT("weather_rain_field_torun"), ELastNeonRegion::Torun, TEXT("Rain"), 1.15f },
		{ TEXT("weather_clear_field_lublin"), ELastNeonRegion::Lublin, TEXT("Clear"), 1.1f }
	};
	for (const FWeatherSpec& Spec : WeatherSpecs)
	{
		FQPYNode WeatherField = MakeNode(FName(Spec.Id), TEXT("weather_program"),
			FString::Printf(TEXT("Pole pogody %s: %s"), Spec.Weather, *GetLastNeonRegionDisplayName(Spec.Region)),
			EQPYNodeType::Field, EQPYDomain::Weather,
			RegionCenterCm(Spec.Region) + FVector(0.0f, 0.0f, 15000.0f), Spec.Region,
			75000.0f, 60, TEXT("ApplyWeatherWeight"));
		WeatherField.WeatherName = Spec.Weather;
		WeatherField.Weight = Spec.Weight;
		AddNode(WeatherField);
		AddEdge(FName(*(TEXT("edge_weather_forecast_") + FString(Spec.Id))), TEXT("weather_program"),
			TEXT("weather_forecast_node"), WeatherField.Id, EQPYEdgeType::DataFlow);
	}

	// --- Program czasu Q-BRAIN ---
	FQPYNode Timeline = MakeNode(TEXT("qbrain_timeline_node"), TEXT("qbrain_time_program"),
		TEXT("Oś czasu Q-BRAIN 4D"), EQPYNodeType::Memory, EQPYDomain::QBRAINTime,
		NeonHouseCm() + FVector(-26000.0f, -26000.0f, 16000.0f), ELastNeonRegion::BielskoBiala,
		60000.0f, 85, TEXT("ReadTimeline"));
	AddNode(Timeline);

	FQPYNode Projection = MakeNode(TEXT("qbrain_projection_node"), TEXT("qbrain_time_program"),
		TEXT("Projekcja wariantów Q-BRAIN"), EQPYNodeType::Forecast, EQPYDomain::QBRAINTime,
		NeonHouseCm() + FVector(0.0f, -26000.0f, 18000.0f), ELastNeonRegion::BielskoBiala,
		60000.0f, 88, TEXT("ProjectVariants"));
	Projection.TimeWindow.bRequiresQBRAINForecast = true;
	AddNode(Projection);

	FQPYNode DecisionGate = MakeNode(TEXT("qbrain_decision_gate"), TEXT("qbrain_time_program"),
		TEXT("Bramka decyzyjna NEON-a"), EQPYNodeType::Gate, EQPYDomain::QBRAINTime,
		NeonHouseCm() + FVector(26000.0f, -26000.0f, 20000.0f), ELastNeonRegion::BielskoBiala,
		65000.0f, 95, TEXT("ResolveProjectedDecision"));
	DecisionGate.NumericParameters.Add(TEXT("qbrain_projection_required"), 1.0f);
	AddNode(DecisionGate);

	AddEdge(TEXT("edge_qbrain_timeline_projection"), TEXT("qbrain_time_program"),
		TEXT("qbrain_timeline_node"), TEXT("qbrain_projection_node"), EQPYEdgeType::DataFlow);
	AddEdge(TEXT("edge_qbrain_projection_decision"), TEXT("qbrain_time_program"),
		TEXT("qbrain_projection_node"), TEXT("qbrain_decision_gate"), EQPYEdgeType::DecisionFlow);
	AddEdge(TEXT("edge_qbrain_decision_seismic"), TEXT("qbrain_time_program"),
		TEXT("qbrain_decision_gate"), TEXT("seismic_strong_quake_gate"), EQPYEdgeType::DecisionFlow);
	AddEdge(TEXT("edge_qbrain_decision_weather"), TEXT("qbrain_time_program"),
		TEXT("qbrain_decision_gate"), TEXT("weather_forecast_node"), EQPYEdgeType::DecisionFlow);
	AddEdge(TEXT("edge_qbrain_decision_fate"), TEXT("qbrain_time_program"),
		TEXT("qbrain_decision_gate"), TEXT("fate_quest_gate"), EQPYEdgeType::DecisionFlow);
	AddEdge(TEXT("edge_qbrain_decision_wolf"), TEXT("qbrain_time_program"),
		TEXT("qbrain_decision_gate"), TEXT("wolf_migration_path"), EQPYEdgeType::DecisionFlow);
}

FQPYQBRAINTimeContext USpatialProgramSubsystem::GetQBRAINTimeContext(ELastNeonRegion Region) const
{
	FQPYQBRAINTimeContext Context;
	const FDateTime Now = FDateTime::Now();
	Context.Hour = Now.GetHour() + Now.GetMinute() / 60.0f;
	Context.HorizonGenerations = 5;

	if (UNeonWorldSubsystem* Neon = GetNeon())
	{
		Context.Generation = Neon->WorldGeneration;
		Context.Hour = Neon->GetWorldHour();
	}

	if (UQBRAINSubsystem* QBRAIN = GetQBRAIN())
	{
		Context.HorizonGenerations = QBRAIN->DefaultHorizonGenerations;
		Context.bForecastAvailable = QBRAIN->LastForecast.bAvailable || !QBRAIN->LastProjections.IsEmpty();
		Context.WeatherForecast = QBRAIN->GetWeatherForecast();
		Context.RecommendedVariant = StaticEnum<EQBRAINVariant>()->GetNameStringByValue(
			static_cast<int64>(QBRAIN->RecommendedVariant));
		Context.SeismicProbability = QBRAIN->GetSeismicQuakeProbability(Region);
		for (const FQBRAINRegionForecast& RegionForecast : QBRAIN->LastForecast.Regions)
		{
			if (RegionForecast.Region == Region)
			{
				Context.StrongQuakeProbability = RegionForecast.ProbabilityStrongQuake;
				break;
			}
		}
	}
	else if (UNeonWorldSubsystem* Neon = GetNeon())
	{
		// Fallback czasu bez Q-BRAIN: pokolenie i zegar NEON-a nadal są osią t.
		Context.bForecastAvailable = true;
		Context.SeismicProbability = Neon->GetSeismicActivity(Region) / 10.0f * 0.6f;
		Context.StrongQuakeProbability = Context.SeismicProbability * 0.25f;
	}
	return Context;
}

bool USpatialProgramSubsystem::FindNode(FName NodeId, FQPYNode& OutNode) const
{
	for (const FQPYNode& Node : Nodes)
	{
		if (Node.Id == NodeId)
		{
			OutNode = Node;
			return true;
		}
	}
	return false;
}

float USpatialProgramSubsystem::DistanceToPolyline2D(const FVector& Location, const TArray<FVector>& Points) const
{
	if (Points.IsEmpty())
	{
		return FLT_MAX;
	}
	if (Points.Num() == 1)
	{
		return FVector::Dist2D(Location, Points[0]);
	}
	float Best = FLT_MAX;
	for (int32 Index = 0; Index + 1 < Points.Num(); ++Index)
	{
		const FVector Closest = FMath::ClosestPointOnSegment(Location, Points[Index], Points[Index + 1]);
		Best = FMath::Min(Best, FVector::Dist2D(Location, Closest));
	}
	return Best;
}

float USpatialProgramSubsystem::FieldStrength(const FQPYNode& Node, const FVector& Location) const
{
	const float Radius = FMath::Max(1.0f, Node.FieldRadiusCm);
	switch (Node.FieldShape)
	{
	case EQPYFieldShape::PathCorridor:
	{
		float Distance = 0.0f;
		if (Node.WaypointsCm.IsEmpty())
		{
			Distance = FVector::Dist2D(Location, Node.PositionCm);
		}
		else
		{
			Distance = DistanceToPolyline2D(Location, Node.WaypointsCm);
		}
		return FMath::Clamp(1.0f - Distance / Radius, 0.0f, 1.0f);
	}
	case EQPYFieldShape::Box:
	{
		const FVector Delta = Location - Node.PositionCm;
		const float MaxDelta = FMath::Max(FMath::Abs(Delta.X), FMath::Max(FMath::Abs(Delta.Y), FMath::Abs(Delta.Z)));
		return MaxDelta > Radius ? 0.0f : FMath::Clamp(1.0f - MaxDelta / Radius, 0.0f, 1.0f);
	}
	case EQPYFieldShape::Sphere:
		return FMath::Clamp(1.0f - FVector::Dist(Location, Node.PositionCm) / Radius, 0.0f, 1.0f);
	case EQPYFieldShape::Cylinder:
	default:
	{
		const float Horizontal = FVector::Dist2D(Location, Node.PositionCm);
		const float VerticalFactor = FMath::Clamp(1.0f - FMath::Abs(Location.Z - Node.PositionCm.Z) / 500000.0f, 0.65f, 1.0f);
		return FMath::Clamp((1.0f - Horizontal / Radius) * VerticalFactor, 0.0f, 1.0f);
	}
	}
}

float USpatialProgramSubsystem::GetFieldStrengthAt(FName NodeId, FVector Location) const
{
	FQPYNode Node;
	return FindNode(NodeId, Node) ? FieldStrength(Node, Location) : 0.0f;
}

bool USpatialProgramSubsystem::IsTimeWindowActive(const FQPYNode& Node, const FQPYQBRAINTimeContext& TimeContext) const
{
	const FQPYTimeWindow& Window = Node.TimeWindow;
	if (Window.GenerationFrom >= 0 && TimeContext.Generation < Window.GenerationFrom)
	{
		return false;
	}
	if (Window.GenerationTo >= 0 && TimeContext.Generation > Window.GenerationTo)
	{
		return false;
	}
	if (Window.HourFrom >= 0.0f && Window.HourTo >= 0.0f)
	{
		if (Window.HourFrom <= Window.HourTo)
		{
			if (TimeContext.Hour < Window.HourFrom || TimeContext.Hour >= Window.HourTo)
			{
				return false;
			}
		}
		else if (TimeContext.Hour < Window.HourFrom && TimeContext.Hour >= Window.HourTo)
		{
			return false;
		}
	}
	if (Window.bRequiresQBRAINForecast && !TimeContext.bForecastAvailable)
	{
		return false;
	}
	return true;
}

bool USpatialProgramSubsystem::IsConditionActive(
	const FQPYNode& Node,
	ELastNeonRegion Region,
	const FQPYEvaluationContext& Context,
	const FQPYQBRAINTimeContext& TimeContext) const
{
	UNeonWorldSubsystem* Neon = GetNeon();
	const FNeonRegionState NodeRegionState = Neon ? Neon->GetRegionState(Node.Region) : FNeonRegionState();

	if (const float* Value = Node.NumericParameters.Find(TEXT("seismic_activity_gt")))
	{
		if (NodeRegionState.SeismicActivity <= FMath::RoundToInt(*Value)) return false;
	}
	if (const float* Value = Node.NumericParameters.Find(TEXT("seismic_activity_gte")))
	{
		if (NodeRegionState.SeismicActivity < FMath::RoundToInt(*Value)) return false;
	}
	if (const float* Value = Node.NumericParameters.Find(TEXT("magic_level_gte")))
	{
		if (NodeRegionState.MagicLevel < FMath::RoundToInt(*Value)) return false;
	}
	if (const float* Value = Node.NumericParameters.Find(TEXT("vegetation_gte")))
	{
		if (NodeRegionState.Vegetation < FMath::RoundToInt(*Value)) return false;
	}
	if (Node.NumericParameters.Contains(TEXT("always_safe")) && !IsAlwaysSeismicSafe(Node.Region))
	{
		return false;
	}
	if (Node.NumericParameters.Contains(TEXT("requires_deed_context")) && !Context.bHasDeed)
	{
		return false;
	}
	if (Node.NumericParameters.Contains(TEXT("event_seismic")))
	{
		const float MinMagnitude = Node.NumericParameters.FindRef(TEXT("min_magnitude"));
		if (!Context.bSeismicEvent || Context.Magnitude < MinMagnitude) return false;
	}
	if (const float* Value = Node.NumericParameters.Find(TEXT("strong_magnitude_threshold")))
	{
		// Bramka silnych wstrząsów wymaga aktywności i projekcji; samą magnitudę
		// sprawdza IsStrongQuakeGateOpen przez kontekst ewaluacji.
		const int32 MinActivity = FMath::RoundToInt(Node.NumericParameters.FindRef(TEXT("strong_min_activity")));
		if (Context.bSeismicEvent && Context.Magnitude >= *Value)
		{
			if (!Neon || Neon->GetSeismicActivity(Region) < MinActivity) return false;
		}
	}
	if (Node.NumericParameters.Contains(TEXT("qbrain_projection_required")) && !TimeContext.bForecastAvailable)
	{
		return false;
	}
	if (Node.bHasFatePath && Context.FatePath != Node.FatePath)
	{
		return false;
	}
	if (const FString* FatePathText = Node.TextParameters.Find(TEXT("fate_path")))
	{
		if (Context.FatePath != FatePathFromName(*FatePathText)) return false;
	}
	if (const FString* EventTitle = Node.TextParameters.Find(TEXT("event_title")))
	{
		bool bEventMatches = Neon && Neon->TodaysEvent.Title == *EventTitle;
		if (!bEventMatches && !Context.SpeciesName.IsEmpty() && Context.SpeciesName == Node.SpeciesName)
		{
			bEventMatches = true; // stworzenie pyta o własną trasę migracji
		}
		if (!bEventMatches)
		{
			if (UQBRAINSubsystem* QBRAIN = GetQBRAIN())
			{
				for (const FQBRAINSpeciesMigrationForecast& Migration : QBRAIN->LastForecast.SpeciesMigrations)
				{
					if (Migration.Species == Node.SpeciesName && Migration.MovementLikelihood >= 0.35f)
					{
						bEventMatches = true;
						break;
					}
				}
			}
		}
		if (!bEventMatches) return false;
	}
	if (Node.Domain == EQPYDomain::Weather && !Node.WeatherName.IsEmpty() && TimeContext.bForecastAvailable)
	{
		float Probability = 0.0f;
		if (Node.WeatherName == TEXT("Clear")) Probability = TimeContext.WeatherForecast.ClearProbability;
		else if (Node.WeatherName == TEXT("Rain")) Probability = TimeContext.WeatherForecast.RainProbability;
		else if (Node.WeatherName == TEXT("Snow")) Probability = TimeContext.WeatherForecast.SnowProbability;
		else if (Node.WeatherName == TEXT("NeonStorm")) Probability = TimeContext.WeatherForecast.NeonStormProbability;
		if (Probability < 0.08f) return false;
	}
	return true;
}

FQPYCommand USpatialProgramSubsystem::MakeCommand(const FQPYNode& Node, float Strength, float Signal, ELastNeonRegion Region) const
{
	FQPYCommand Command;
	Command.NodeId = Node.Id;
	Command.Domain = Node.Domain;
	Command.Command = Node.Command.IsEmpty() ? TEXT("ExecuteSpatialNode") : Node.Command;
	Command.Region = Node.Region;
	Command.Strength = Strength;
	Command.Signal = Signal;
	Command.QuestId = Node.QuestId;
	Command.WeatherName = Node.WeatherName;
	Command.SpeciesName = Node.SpeciesName;
	Command.Weight = Node.Weight;
	Command.RiskModifier = Node.RiskModifier;
	Command.WaypointsCm = Node.WaypointsCm;
	(void)Region;
	return Command;
}

FQPYEvaluation USpatialProgramSubsystem::EvaluateLocal(FVector Location, ELastNeonRegion Region, FQPYEvaluationContext Context) const
{
	FQPYEvaluation Result;
	Result.bAvailable = true;
	Result.bFromCore = false;
	Result.PositionCm = Location;
	Result.Region = Region;
	Result.TimeContext = GetQBRAINTimeContext(Region);

	TMap<FName, const FQPYNode*> ById;
	for (const FQPYNode& Node : Nodes)
	{
		ById.Add(Node.Id, &Node);
	}

	ELastNeonRegion GeometricRegion = Region;
	if (UWorldMapSubsystem* WorldMap = GetWorldMap())
	{
		GeometricRegion = WorldMap->GetRegionAtLocation(Location);
	}

	TMap<FName, float> Signals;
	TSet<FName> Active;
	for (const FQPYNode& Node : Nodes)
	{
		if (!Node.bEnabled) continue;
		if (!IsTimeWindowActive(Node, Result.TimeContext)) continue;
		if (!IsConditionActive(Node, Region, Context, Result.TimeContext)) continue;

		const float Strength = FieldStrength(Node, Location);
		const bool bRegionMatch = Node.Region == Region || Node.Region == GeometricRegion;
		const bool bRegionAddressable = Node.Type == EQPYNodeType::Sensor || Node.Type == EQPYNodeType::Rule
			|| Node.Type == EQPYNodeType::Gate || Node.Type == EQPYNodeType::Forecast
			|| Node.Type == EQPYNodeType::Memory || Node.Type == EQPYNodeType::SafetyGuard;
		if (Strength > 0.0f || (bRegionMatch && bRegionAddressable))
		{
			Active.Add(Node.Id);
			Signals.Add(Node.Id, FMath::Max(Strength, bRegionMatch ? 0.35f : 0.0f));
		}
	}

	// Propagacja sygnałów po krawędziach. Sygnał nie omija geometrii pól:
	// pole i ścieżka wymagają zasięgu albo zgodności regionu, bramki i
	// akcje mogą przyjąć sygnał zdalnie.
	for (int32 Round = 0; Round < 8; ++Round)
	{
		bool bChanged = false;
		for (const FQPYEdge& Edge : Edges)
		{
			if (Edge.Type == EQPYEdgeType::Inhibits) continue;
			if (!Active.Contains(Edge.FromNode)) continue;
			const FQPYNode* Target = ById.FindRef(Edge.ToNode);
			if (!Target || !Target->bEnabled) continue;

			const float TargetStrength = FieldStrength(*Target, Location);
			const bool bTargetRegionMatch = Target->Region == Region || Target->Region == GeometricRegion;
			const bool bRemotelyAddressable = Target->Type == EQPYNodeType::Gate || Target->Type == EQPYNodeType::Action
				|| Target->Type == EQPYNodeType::Quest || Target->Type == EQPYNodeType::Forecast
				|| Target->Type == EQPYNodeType::Memory;
			if (!bRemotelyAddressable && TargetStrength <= 0.0f && !bTargetRegionMatch) continue;
			if (!IsTimeWindowActive(*Target, Result.TimeContext)) continue;
			if (!IsConditionActive(*Target, Region, Context, Result.TimeContext)) continue;

			float Incoming = Signals.FindRef(Edge.FromNode) * Edge.Weight;
			if (Edge.Type == EQPYEdgeType::Amplifies) Incoming *= 1.25f;
			if (Incoming <= 0.0f) continue;

			const float Previous = Signals.FindRef(Target->Id);
			const float NewSignal = FMath::Max3(Previous, FMath::Clamp(Incoming, 0.0f, 1.0f), TargetStrength);
			if (!Active.Contains(Target->Id) || NewSignal > Previous + 0.001f)
			{
				Active.Add(Target->Id);
				Signals.Add(Target->Id, NewSignal);
				bChanged = true;
			}
		}
		if (!bChanged) break;
	}

	// Hamowanie: krawędzie inhibits i pola ochronne zatrzymują polecenia.
	TSet<FName> Blocked;
	for (const FQPYEdge& Edge : Edges)
	{
		if (Edge.Type != EQPYEdgeType::Inhibits) continue;
		if (!Active.Contains(Edge.FromNode) || !Active.Contains(Edge.ToNode)) continue;
		const FQPYNode* Source = ById.FindRef(Edge.FromNode);
		const FQPYNode* Target = ById.FindRef(Edge.ToNode);
		if (Source && Target && Source->Priority >= Target->Priority)
		{
			Blocked.Add(Target->Id);
		}
	}
	UNeonWorldSubsystem* Neon = GetNeon();
	for (const FName NodeId : Active)
	{
		const FQPYNode* Node = ById.FindRef(NodeId);
		if (!Node || Node->Domain != EQPYDomain::Seismic || !Node->bDestructive) continue;
		const bool bNodeRegionSafe = IsAlwaysSeismicSafe(Node->Region)
			|| (Neon && Neon->GetSeismicActivity(Node->Region) <= 0);
		if (bNodeRegionSafe || IsAlwaysSeismicSafe(Region))
		{
			Blocked.Add(NodeId);
		}
	}
	for (const FName NodeId : Blocked)
	{
		Active.Remove(NodeId);
	}

	TArray<const FQPYNode*> ActiveNodes;
	for (const FName NodeId : Active)
	{
		if (const FQPYNode* Node = ById.FindRef(NodeId))
		{
			ActiveNodes.Add(Node);
		}
	}
	ActiveNodes.Sort([](const FQPYNode& A, const FQPYNode& B)
	{
		if (A.Priority != B.Priority) return A.Priority > B.Priority;
		return A.Id.ToString() < B.Id.ToString();
	});

	float SeismicModifier = 1.0f;
	bool bDestructionAllowed = Neon && Neon->IsSeismicRegion(Region) && !IsAlwaysSeismicSafe(Region);
	for (const FQPYNode* Node : ActiveNodes)
	{
		Result.ActiveNodeIds.Add(Node->Id);
		const bool bCommandNode = Node->Type == EQPYNodeType::Action || Node->Type == EQPYNodeType::Field
			|| Node->Type == EQPYNodeType::Rule || Node->Type == EQPYNodeType::Gate
			|| Node->Type == EQPYNodeType::Quest || Node->Type == EQPYNodeType::Path
			|| Node->Type == EQPYNodeType::Forecast || Node->Type == EQPYNodeType::SafetyGuard;
		if (!bCommandNode) continue;

		const float Strength = FieldStrength(*Node, Location);
		const FQPYCommand Command = MakeCommand(*Node, Strength, Signals.FindRef(Node->Id), Region);
		Result.Commands.Add(Command);

		if (Command.Domain == EQPYDomain::Seismic)
		{
			if (Command.Command == TEXT("ForbidSeismicDestruction"))
			{
				bDestructionAllowed = false;
				SeismicModifier = 0.0f;
			}
			else if (Node->Region == Region)
			{
				SeismicModifier *= 1.0f + (Command.RiskModifier - 1.0f) * FMath::Max(Strength, Signals.FindRef(Node->Id));
			}
		}
		if (Command.Domain == EQPYDomain::Weather && !Command.WeatherName.IsEmpty() && Node->Region == Region)
		{
			const FName WeatherKey(*Command.WeatherName);
			Result.WeatherWeights.Add(WeatherKey, Result.WeatherWeights.FindRef(WeatherKey, 1.0f) * Command.Weight);
		}
		if (Command.Domain == EQPYDomain::Migration && !Command.WaypointsCm.IsEmpty())
		{
			Result.MigrationRoutes.Add(Command);
		}
		if (Command.Command == TEXT("OfferQuest") && Command.QuestId != NAME_None)
		{
			Result.QuestIds.AddUnique(Command.QuestId);
		}
	}

	Result.SeismicRiskModifier = FMath::Clamp(SeismicModifier, 0.0f, 3.0f);
	Result.bSeismicDestructionAllowed = bDestructionAllowed;
	Result.Conflicts = DetectConflicts();
	Result.Summary = FString::Printf(
		TEXT("QPY SPATIAL: %d aktywnych węzłów w regionie %s, pokolenie %d, czas Q-BRAIN t=%.2f."),
		Result.ActiveNodeIds.Num(), *GetLastNeonRegionDisplayName(Region),
		Result.TimeContext.Generation, Result.TimeContext.Hour);
	return Result;
}

TArray<FQPYConflict> USpatialProgramSubsystem::DetectConflicts() const
{
	TArray<FQPYConflict> Result;
	auto AddConflict = [&Result](const FString& Kind, const FString& Severity, const TArray<FName>& NodeIds,
		const FString& Description, const FString& Recommendation, const FString& Resolution)
	{
		FQPYConflict Conflict;
		Conflict.Id = FName(*FString::Printf(TEXT("qpy_conflict_%d"), Result.Num() + 1));
		Conflict.Kind = Kind;
		Conflict.Severity = Severity;
		Conflict.NodeIds = NodeIds;
		Conflict.Description = Description;
		Conflict.Recommendation = Recommendation;
		Conflict.Resolution = Resolution;
		Result.Add(Conflict);
	};

	UWorldMapSubsystem* WorldMap = GetWorldMap();
	UNeonWorldSubsystem* Neon = GetNeon();
	TMap<FName, const FQPYNode*> ById;
	for (const FQPYNode& Node : Nodes)
	{
		ById.Add(Node.Id, &Node);
		if (FMath::Abs(Node.PositionCm.X) > WorldHalfSizeCm || FMath::Abs(Node.PositionCm.Y) > WorldHalfSizeCm)
		{
			AddConflict(TEXT("node_outside_world"), TEXT("error"), { Node.Id },
				FString::Printf(TEXT("Węzeł %s leży poza światem 7,5 x 7,5 km."), *Node.Id.ToString()),
				TEXT("Przesuń węzeł do granic świata albo usuń go z programu."),
				TEXT("node_disabled_by_safety"));
		}
		if (WorldMap)
		{
			const ELastNeonRegion GeometricRegion = WorldMap->GetRegionAtLocation(Node.PositionCm);
			if (GeometricRegion != Node.Region)
			{
				AddConflict(TEXT("region_geometry_mismatch"), TEXT("warning"), { Node.Id },
					FString::Printf(TEXT("Węzeł %s deklaruje region %s, ale geometria wskazuje %s."),
						*Node.Id.ToString(), *RegionToName(Node.Region), *RegionToName(GeometricRegion)),
					TEXT("Ustaw region zgodnie z pozycją albo przesuń węzeł do deklarowanego regionu."),
					TEXT("geometry_wins"));
			}
		}
		if (Node.Domain == EQPYDomain::Seismic && Node.bDestructive)
		{
			if (IsAlwaysSeismicSafe(Node.Region) || (Neon && Neon->GetSeismicActivity(Node.Region) <= 0))
			{
				AddConflict(TEXT("destructive_field_in_safe_region"), TEXT("error"), { Node.Id },
					FString::Printf(TEXT("Destrukcyjne pole sejsmiczne %s znajduje się w regionie bezpiecznym."), *Node.Id.ToString()),
					TEXT("NEON powinien wyłączyć pole albo przenieść je do regionu sejsmicznego."),
					TEXT("safety_guard_wins"));
			}
		}
	}

	// Nakładające się pola sprzeczne: różne ścieżki losu albo różne pogody.
	for (int32 LeftIndex = 0; LeftIndex < Nodes.Num(); ++LeftIndex)
	{
		for (int32 RightIndex = LeftIndex + 1; RightIndex < Nodes.Num(); ++RightIndex)
		{
			const FQPYNode& Left = Nodes[LeftIndex];
			const FQPYNode& Right = Nodes[RightIndex];
			if (!Left.bEnabled || !Right.bEnabled) continue;
			if (Left.FieldShape == EQPYFieldShape::PathCorridor || Right.FieldShape == EQPYFieldShape::PathCorridor) continue;
			const float Distance = FVector::Dist2D(Left.PositionCm, Right.PositionCm);
			if (Distance >= Left.FieldRadiusCm + Right.FieldRadiusCm) continue;

			FString Reason;
			if (Left.bHasFatePath && Right.bHasFatePath && Left.FatePath != Right.FatePath)
			{
				Reason = FString::Printf(TEXT("ścieżka %s kontra %s"), *FatePathToName(Left.FatePath), *FatePathToName(Right.FatePath));
			}
			else if (Left.Domain == EQPYDomain::Weather && Right.Domain == EQPYDomain::Weather
				&& !Left.WeatherName.IsEmpty() && Left.WeatherName != Right.WeatherName)
			{
				Reason = FString::Printf(TEXT("pogoda %s kontra %s"), *Left.WeatherName, *Right.WeatherName);
			}
			else if (Left.Domain == EQPYDomain::Seismic && Right.Domain == EQPYDomain::Seismic
				&& Left.bDestructive != Right.bDestructive
				&& (Left.Command == TEXT("ForbidSeismicDestruction") || Right.Command == TEXT("ForbidSeismicDestruction")))
			{
				Reason = TEXT("pole destrukcyjne przecina pole ochronne");
			}
			if (!Reason.IsEmpty())
			{
				const FQPYNode& Winner = Left.Priority >= Right.Priority ? Left : Right;
				AddConflict(TEXT("overlapping_contradictory_fields"), TEXT("warning"), { Left.Id, Right.Id },
					FString::Printf(TEXT("Pola %s i %s przecinają się: %s."), *Left.Id.ToString(), *Right.Id.ToString(), *Reason),
					TEXT("NEON powinien rozdzielić pola, zmienić priorytet albo dodać bramkę rozstrzygającą."),
					FString::Printf(TEXT("winner:%s"), *Winner.Id.ToString()));
			}
		}
	}

	// Cykle decyzyjne bez bramki czasowej.
	TMap<FName, TArray<FName>> Outgoing;
	for (const FQPYEdge& Edge : Edges)
	{
		if (Edge.Type == EQPYEdgeType::DecisionFlow || Edge.Type == EQPYEdgeType::Triggers)
		{
			Outgoing.FindOrAdd(Edge.FromNode).Add(Edge.ToNode);
		}
	}
	TSet<FName> Visiting;
	TSet<FName> Visited;
	TFunction<bool(FName)> HasCycle = [&](FName NodeId) -> bool
	{
		if (Visiting.Contains(NodeId)) return true;
		if (Visited.Contains(NodeId)) return false;
		Visiting.Add(NodeId);
		for (const FName Next : Outgoing.FindRef(NodeId))
		{
			if (HasCycle(Next)) return true;
		}
		Visiting.Remove(NodeId);
		Visited.Add(NodeId);
		return false;
	};
	for (const FQPYNode& Node : Nodes)
	{
		if (Node.Type == EQPYNodeType::Gate && HasCycle(Node.Id))
		{
			AddConflict(TEXT("decision_cycle_without_time_gate"), TEXT("warning"), { Node.Id },
				FString::Printf(TEXT("Bramka %s uczestniczy w cyklu decyzyjnym bez wyraźnej bramki czasowej."), *Node.Id.ToString()),
				TEXT("Dodaj węzeł Q-BRAIN albo okno czasowe rozrywające cykl."),
				TEXT("requires_qbrain_time_gate"));
			break;
		}
	}

	for (const FQPYNode& Node : Nodes)
	{
		if (Node.Type != EQPYNodeType::Action && Node.Type != EQPYNodeType::Quest) continue;
		bool bHasIncoming = false;
		for (const FQPYEdge& Edge : Edges)
		{
			if (Edge.ToNode == Node.Id) { bHasIncoming = true; break; }
		}
		if (!bHasIncoming)
		{
			AddConflict(TEXT("orphan_action"), TEXT("info"), { Node.Id },
				FString::Printf(TEXT("Akcja %s nie ma wejścia z programu przestrzennego."), *Node.Id.ToString()),
				TEXT("Połącz akcję z sensorem, polem albo bramką decyzyjną."),
				TEXT("connect_to_program"));
		}
	}
	return Result;
}

void USpatialProgramSubsystem::RecalculateConflicts()
{
	Conflicts = DetectConflicts();
	OnConflictsUpdated.Broadcast();
}

float USpatialProgramSubsystem::GetSeismicScheduleMultiplier(ELastNeonRegion Region) const
{
	UNeonWorldSubsystem* Neon = GetNeon();
	if (!Neon || !Neon->IsSeismicRegion(Region) || IsAlwaysSeismicSafe(Region))
	{
		return 0.0f;
	}
	FQPYEvaluationContext Context;
	const FQPYEvaluation Evaluation = EvaluateLocal(RegionCenterCm(Region), Region, Context);
	return Evaluation.SeismicRiskModifier;
}

bool USpatialProgramSubsystem::IsStrongQuakeGateOpen(ELastNeonRegion Region) const
{
	UNeonWorldSubsystem* Neon = GetNeon();
	if (!Neon || !Neon->IsSeismicRegion(Region) || Neon->GetSeismicActivity(Region) < 5)
	{
		return false;
	}
	FQPYEvaluationContext Context;
	Context.bSeismicEvent = true;
	Context.Magnitude = 6.5f;
	const FQPYEvaluation Evaluation = EvaluateLocal(RegionCenterCm(Region), Region, Context);
	return Evaluation.ActiveNodeIds.Contains(TEXT("seismic_strong_quake_gate"));
}

bool USpatialProgramSubsystem::IsSeismicDestructionAllowed(ELastNeonRegion Region) const
{
	UNeonWorldSubsystem* Neon = GetNeon();
	if (!Neon || !Neon->IsSeismicRegion(Region) || IsAlwaysSeismicSafe(Region))
	{
		return false;
	}
	FQPYEvaluationContext Context;
	const FQPYEvaluation Evaluation = EvaluateLocal(RegionCenterCm(Region), Region, Context);
	return Evaluation.bSeismicDestructionAllowed;
}

TMap<FName, float> USpatialProgramSubsystem::GetWeatherWeights(ELastNeonRegion Region) const
{
	FQPYEvaluationContext Context;
	const FQPYEvaluation Evaluation = EvaluateLocal(RegionCenterCm(Region), Region, Context);
	return Evaluation.WeatherWeights;
}

float USpatialProgramSubsystem::GetWeatherWeight(ELastNeonRegion Region, FName WeatherName) const
{
	return GetWeatherWeights(Region).FindRef(WeatherName, 1.0f);
}

bool USpatialProgramSubsystem::IsMigrationRouteActive(const FString& SpeciesName, FVector CurrentLocation) const
{
	for (const FQPYNode& Node : Nodes)
	{
		if (Node.Type != EQPYNodeType::Path || Node.SpeciesName != SpeciesName) continue;
		FQPYEvaluationContext Context;
		Context.SpeciesName = SpeciesName;
		const ELastNeonRegion Region = GetWorldMap() ? GetWorldMap()->GetRegionAtLocation(CurrentLocation) : Node.Region;
		const FQPYEvaluation Evaluation = EvaluateLocal(CurrentLocation, Region, Context);
		if (Evaluation.ActiveNodeIds.Contains(Node.Id))
		{
			return true;
		}
		// Stworzenie na trasie regionalnej może dołączyć do migracji,
		// nawet jeśli stoi poza wąskim korytarzem ścieżki.
		for (const FVector& Waypoint : Node.WaypointsCm)
		{
			if (GetWorldMap() && GetWorldMap()->GetRegionAtLocation(Waypoint) == Region)
			{
				return true;
			}
		}
	}
	return false;
}

bool USpatialProgramSubsystem::GetMigrationWaypoint(const FString& SpeciesName, FVector CurrentLocation, FVector& OutWaypoint) const
{
	for (const FQPYNode& Node : Nodes)
	{
		if (Node.Type != EQPYNodeType::Path || Node.SpeciesName != SpeciesName || Node.WaypointsCm.Num() < 2) continue;
		if (!IsMigrationRouteActive(SpeciesName, CurrentLocation)) continue;

		int32 BestSegment = 0;
		float BestDistance = FLT_MAX;
		for (int32 Index = 0; Index + 1 < Node.WaypointsCm.Num(); ++Index)
		{
			const FVector Closest = FMath::ClosestPointOnSegment(CurrentLocation, Node.WaypointsCm[Index], Node.WaypointsCm[Index + 1]);
			const float Distance = FVector::Dist2D(CurrentLocation, Closest);
			if (Distance < BestDistance)
			{
				BestDistance = Distance;
				BestSegment = Index;
			}
		}
		const FVector& FinalWaypoint = Node.WaypointsCm.Last();
		if (FVector::Dist2D(CurrentLocation, FinalWaypoint) < 20000.0f)
		{
			return false; // migracja dotarła do regionu docelowego
		}
		OutWaypoint = Node.WaypointsCm[BestSegment + 1];
		return true;
	}
	return false;
}

FQPYEvaluationContext USpatialProgramSubsystem::BuildPlayerContext(AActor* Player) const
{
	FQPYEvaluationContext Context;
	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GameInstance = World->GetGameInstance())
		{
			if (UPlayerAccountSubsystem* Accounts = GameInstance->GetSubsystem<UPlayerAccountSubsystem>())
			{
				if (Accounts->IsLoggedIn())
				{
					Context.PlayerName = Accounts->GetCurrentAccount().Username;
				}
			}
		}
	}
	if (Player)
	{
		if (UFateComponent* Fate = Player->FindComponentByClass<UFateComponent>())
		{
			Context.Morality = Fate->MoralityScore;
			Context.FatePath = Fate->GetFatePath();
		}
		if (UWorld* World = GetWorld())
		{
			if (USeismicSubsystem* Seismic = World->GetSubsystem<USeismicSubsystem>())
			{
				for (const FSeismicEvent& Event : Seismic->GetActiveEvents())
				{
					const ELastNeonRegion PlayerRegion = GetWorldMap()
						? GetWorldMap()->GetRegionAtLocation(Player->GetActorLocation())
						: Event.Region;
					if (Event.Region == PlayerRegion)
					{
						Context.bSeismicEvent = true;
						Context.Magnitude = Event.Magnitude;
						break;
					}
				}
			}
		}
	}
	return Context;
}

void USpatialProgramSubsystem::ApplyEvaluationToPlayer(const FQPYEvaluation& Evaluation, AActor* Player)
{
	if (!Player)
	{
		return;
	}
	UQuestComponent* Quest = Player->FindComponentByClass<UQuestComponent>();
	if (!Quest)
	{
		return;
	}
	for (const FName QuestId : Evaluation.QuestIds)
	{
		if (QuestId == TEXT("Seismic_RescueSurvivors"))
		{
			// Zadanie ratunkowe tylko podczas aktywnego wstrząsu w regionie gracza.
			bool bRescueActive = false;
			if (UWorld* World = GetWorld())
			{
				if (USeismicSubsystem* Seismic = World->GetSubsystem<USeismicSubsystem>())
				{
					for (const FSeismicEvent& Event : Seismic->GetActiveEvents())
					{
						if (Event.Region == Evaluation.Region && Event.Magnitude >= 5.0f)
						{
							bRescueActive = true;
							break;
						}
					}
				}
			}
			if (!bRescueActive) continue;
		}
		Quest->AcceptQuest(QuestId);
	}
}

FQPYEvaluation USpatialProgramSubsystem::EvaluateAtLocation(FVector Location, FQPYEvaluationContext Context)
{
	ELastNeonRegion Region = ELastNeonRegion::BielskoBiala;
	if (UWorldMapSubsystem* WorldMap = GetWorldMap())
	{
		Region = WorldMap->GetRegionAtLocation(Location);
	}
	FQPYEvaluation Evaluation = EvaluateLocal(Location, Region, Context);
	LastEvaluation = Evaluation;
	RefreshVisualizationActivity(Evaluation);
	OnEvaluationUpdated.Broadcast(Evaluation);
	RequestEvaluateFromCore(Location, Region, Context);
	return Evaluation;
}

FQPYEvaluation USpatialProgramSubsystem::EvaluateForPlayer(AActor* Player)
{
	if (!Player)
	{
		return LastEvaluation;
	}
	PendingEvaluationPlayer = Player;
	const FQPYEvaluationContext Context = BuildPlayerContext(Player);
	FQPYEvaluation Evaluation = EvaluateAtLocation(Player->GetActorLocation(), Context);
	ApplyEvaluationToPlayer(Evaluation, Player);
	return Evaluation;
}

void USpatialProgramSubsystem::EvaluatePlayerDeed(AActor* Player, ELastNeonDeed Deed, float MoralityScore)
{
	if (!Player)
	{
		return;
	}
	PendingEvaluationPlayer = Player;
	FQPYEvaluationContext Context = BuildPlayerContext(Player);
	Context.bHasDeed = true;
	Context.Deed = Deed;
	Context.Morality = MoralityScore;
	Context.FatePath = MoralityScore >= 30.0f ? EFatePath::Pure
		: (MoralityScore <= -30.0f ? EFatePath::Guilty : EFatePath::Neutral);
	const FQPYEvaluation Evaluation = EvaluateAtLocation(Player->GetActorLocation(), Context);
	ApplyEvaluationToPlayer(Evaluation, Player);
}

void USpatialProgramSubsystem::PlayerEvaluationTick()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(World, 0))
	{
		EvaluateForPlayer(Pawn);
	}
}

void USpatialProgramSubsystem::HandleQBRAINForecastUpdated(FQBRAINForecast Forecast)
{
	(void)Forecast;
	PlayerEvaluationTick();
}

void USpatialProgramSubsystem::HandleQBRAINProjectionUpdated(FQBRAINVariantProjection Projection)
{
	(void)Projection;
	PlayerEvaluationTick();
}

void USpatialProgramSubsystem::HandleNeonWorldEvent(FNeonWorldEvent Event)
{
	(void)Event;
	PlayerEvaluationTick();
}

void USpatialProgramSubsystem::DestroyVisualization()
{
	for (TPair<FName, TObjectPtr<AQPYNodeActor>>& Pair : NodeActors)
	{
		if (Pair.Value) Pair.Value->Destroy();
	}
	for (TPair<FName, TObjectPtr<AQPYEdgeActor>>& Pair : EdgeActors)
	{
		if (Pair.Value) Pair.Value->Destroy();
	}
	for (TObjectPtr<AQPYEdgeActor>& Actor : PathActors)
	{
		if (Actor) Actor->Destroy();
	}
	NodeActors.Reset();
	EdgeActors.Reset();
	PathActors.Reset();
}

void USpatialProgramSubsystem::RebuildVisualization()
{
	DestroyVisualization();
	UWorld* World = GetWorld();
	if (!World || !bVisualizationVisible)
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	TMap<FName, FVector> NodePositions;
	for (const FQPYNode& Node : Nodes)
	{
		NodePositions.Add(Node.Id, Node.PositionCm);
		if (!NodeActorClass) continue;
		if (AQPYNodeActor* Actor = World->SpawnActor<AQPYNodeActor>(NodeActorClass, Node.PositionCm, FRotator::ZeroRotator, SpawnParams))
		{
			Actor->InitializeNode(Node);
			Actor->SetLabelVisible(bLabelsVisible);
			NodeActors.Add(Node.Id, Actor);
		}
	}

	for (const FQPYEdge& Edge : Edges)
	{
		const FVector* From = NodePositions.Find(Edge.FromNode);
		const FVector* To = NodePositions.Find(Edge.ToNode);
		if (!From || !To || !EdgeActorClass) continue;
		if (AQPYEdgeActor* Actor = World->SpawnActor<AQPYEdgeActor>(EdgeActorClass, FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams))
		{
			Actor->InitializeEdge(Edge, *From, *To);
			EdgeActors.Add(Edge.Id, Actor);
		}
	}

	for (const FQPYNode& Node : Nodes)
	{
		if (Node.Type != EQPYNodeType::Path || Node.WaypointsCm.Num() < 2 || !EdgeActorClass) continue;
		if (AQPYEdgeActor* Actor = World->SpawnActor<AQPYEdgeActor>(EdgeActorClass, FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams))
		{
			const FLinearColor Color = Node.SpeciesName == TEXT("Kruk runiczny")
				? FLinearColor(1.0f, 0.75f, 0.2f) : FLinearColor(0.15f, 0.85f, 1.0f);
			Actor->InitializePath(Node.Id, Node.WaypointsCm, Color);
			PathActors.Add(Actor);
		}
	}
	RefreshVisualizationActivity(LastEvaluation);
}

void USpatialProgramSubsystem::RefreshVisualizationActivity(const FQPYEvaluation& Evaluation)
{
	TSet<FName> ActiveIds;
	for (const FName NodeId : Evaluation.ActiveNodeIds)
	{
		ActiveIds.Add(NodeId);
	}
	for (TPair<FName, TObjectPtr<AQPYNodeActor>>& Pair : NodeActors)
	{
		if (!Pair.Value) continue;
		float Strength = 0.0f;
		for (const FQPYCommand& Command : Evaluation.Commands)
		{
			if (Command.NodeId == Pair.Key)
			{
				Strength = FMath::Max(Command.Strength, Command.Signal);
				break;
			}
		}
		Pair.Value->SetQPYActive(ActiveIds.Contains(Pair.Key), Strength);
	}
	for (const FQPYEdge& Edge : Edges)
	{
		if (TObjectPtr<AQPYEdgeActor>* Actor = EdgeActors.Find(Edge.Id))
		{
			if (*Actor)
			{
				(*Actor)->SetQPYActive(ActiveIds.Contains(Edge.FromNode) && ActiveIds.Contains(Edge.ToNode), 0.7f);
			}
		}
	}
}

void USpatialProgramSubsystem::SetVisualizationVisible(bool bVisible)
{
	bVisualizationVisible = bVisible;
	RebuildVisualization();
}

void USpatialProgramSubsystem::SetLabelsVisible(bool bVisible)
{
	bLabelsVisible = bVisible;
	for (TPair<FName, TObjectPtr<AQPYNodeActor>>& Pair : NodeActors)
	{
		if (Pair.Value) Pair.Value->SetLabelVisible(bVisible);
	}
}

bool USpatialProgramSubsystem::AdminAddNodeAtLocation(FVector Location, EQPYNodeType Type, EQPYDomain Domain, float FieldRadiusCm, FString Command)
{
	if (!IsAdminPlayer())
	{
		UE_LOG(LogTemp, Warning, TEXT("QPY: tylko admin Marcus może stawiać węzły programu przestrzennego."));
		return false;
	}
	ELastNeonRegion Region = ELastNeonRegion::BielskoBiala;
	if (UWorldMapSubsystem* WorldMap = GetWorldMap())
	{
		Region = WorldMap->GetRegionAtLocation(Location);
	}
	bool bProgramExists = false;
	for (const FQPYProgram& Program : Programs)
	{
		if (Program.Id == TEXT("admin_program")) bProgramExists = true;
	}
	if (!bProgramExists)
	{
		AddProgram(TEXT("admin_program"), TEXT("Program admina Marcusa"), EQPYDomain::Admin,
			TEXT("Węzły stawiane przez Marcusa gestem w przestrzeni świata."));
	}

	AdminNodeCounter++;
	FQPYNode Node;
	Node.Id = FName(*FString::Printf(TEXT("admin_node_%d"), AdminNodeCounter));
	Node.ProgramId = TEXT("admin_program");
	Node.Name = FString::Printf(TEXT("Węzeł admina %d"), AdminNodeCounter);
	Node.Type = Type;
	Node.Domain = Domain;
	Node.PositionCm = Location;
	Node.Region = Region;
	Node.FieldRadiusCm = FMath::Clamp(FieldRadiusCm, 100.0f, 375000.0f);
	Node.FieldShape = Type == EQPYNodeType::Path ? EQPYFieldShape::PathCorridor : EQPYFieldShape::Cylinder;
	Node.Priority = 80;
	Node.Command = Command;
	Node.Source = TEXT("Marcus");
	Node.TimeWindow.GenerationFrom = GetNeon() ? GetNeon()->WorldGeneration : 0;
	Node.TimeWindow.ProjectionHorizonGenerations = 5;
	if (Node.Command.IsEmpty())
	{
		switch (Domain)
		{
		case EQPYDomain::Seismic:
			Node.Command = Type == EQPYNodeType::SafetyGuard ? TEXT("ForbidSeismicDestruction") : TEXT("ApplySeismicRiskModifier");
			Node.RiskModifier = Type == EQPYNodeType::SafetyGuard ? 0.0f : 1.1f;
			Node.bSafetyGuard = Type == EQPYNodeType::SafetyGuard;
			Node.bDestructive = Type != EQPYNodeType::SafetyGuard;
			break;
		case EQPYDomain::Weather:
			Node.Command = TEXT("ApplyWeatherWeight");
			Node.WeatherName = TEXT("Clear");
			Node.Weight = 1.2f;
			break;
		case EQPYDomain::Fate:
			Node.Command = TEXT("OfferQuest");
			Node.QuestId = TEXT("Fate_Neutral_Path");
			Node.bHasFatePath = true;
			Node.FatePath = EFatePath::Neutral;
			break;
		case EQPYDomain::Migration:
			Node.Command = TEXT("FollowMigrationPath");
			Node.SpeciesName = TEXT("Neonowy wilk");
			Node.WaypointsCm = { Location, RegionCenterCm(Region) + FVector(0.0f, 0.0f, 4000.0f) };
			break;
		default:
			Node.Command = TEXT("ExecuteSpatialNode");
			break;
		}
	}
	else if (Node.Command.StartsWith(TEXT("Fate_")) || Node.Command.StartsWith(TEXT("Seismic_"))
		|| Node.Command.StartsWith(TEXT("Shared_")) || Node.Command.StartsWith(TEXT("Story_")))
	{
		Node.QuestId = FName(*Node.Command);
		Node.Command = TEXT("OfferQuest");
	}
	Nodes.Add(Node);
	RecalculateConflicts();
	RebuildVisualization();
	OnProgramUpdated.Broadcast(false);

	if (!GetCoreEndpoint().IsEmpty())
	{
		TSharedPtr<FJsonObject> Payload = MakeShareable(new FJsonObject());
		Payload->SetStringField(TEXT("actor"), TEXT("Marcus"));
		Payload->SetBoolField(TEXT("admin"), true);
		Payload->SetStringField(TEXT("id"), Node.Id.ToString());
		Payload->SetStringField(TEXT("program_id"), Node.ProgramId.ToString());
		Payload->SetStringField(TEXT("name"), Node.Name);
		Payload->SetStringField(TEXT("type"), NodeTypeToName(Node.Type));
		Payload->SetStringField(TEXT("domain"), DomainToName(Node.Domain));
		Payload->SetStringField(TEXT("region"), RegionToName(Node.Region));
		Payload->SetNumberField(TEXT("field_radius_m"), Node.FieldRadiusCm / MetersToCm);
		Payload->SetStringField(TEXT("field_shape"), FieldShapeToName(Node.FieldShape));
		Payload->SetNumberField(TEXT("priority"), Node.Priority);

		TSharedPtr<FJsonObject> Position = MakeShareable(new FJsonObject());
		Position->SetNumberField(TEXT("x"), Node.PositionCm.X / MetersToCm);
		Position->SetNumberField(TEXT("y"), Node.PositionCm.Y / MetersToCm);
		Position->SetNumberField(TEXT("z"), Node.PositionCm.Z / MetersToCm);
		Payload->SetObjectField(TEXT("position"), Position);

		TSharedPtr<FJsonObject> Parameters = MakeShareable(new FJsonObject());
		TSharedPtr<FJsonObject> CommandObject = MakeShareable(new FJsonObject());
		CommandObject->SetStringField(TEXT("action"), Node.Command);
		if (Node.QuestId != NAME_None) CommandObject->SetStringField(TEXT("quest_id"), Node.QuestId.ToString());
		Parameters->SetObjectField(TEXT("command"), CommandObject);
		if (!Node.WeatherName.IsEmpty()) Parameters->SetStringField(TEXT("weather"), Node.WeatherName);
		if (!Node.SpeciesName.IsEmpty()) Parameters->SetStringField(TEXT("species"), Node.SpeciesName);
		Parameters->SetNumberField(TEXT("weight"), Node.Weight);
		Parameters->SetNumberField(TEXT("risk_modifier"), Node.RiskModifier);
		Payload->SetObjectField(TEXT("parameters"), Parameters);

		FString Body;
		TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
		FJsonSerializer::Serialize(Payload.ToSharedRef(), Writer);
		SendPostJson(TEXT("/qpy/node"), Body, &USpatialProgramSubsystem::OnNodeResponse);
	}
	return true;
}

bool USpatialProgramSubsystem::AdminConnectNodes(FName FromNode, FName ToNode, EQPYEdgeType Type)
{
	if (!IsAdminPlayer())
	{
		UE_LOG(LogTemp, Warning, TEXT("QPY: tylko admin Marcus może łączyć węzły programu przestrzennego."));
		return false;
	}
	FQPYNode From;
	FQPYNode To;
	if (!FindNode(FromNode, From) || !FindNode(ToNode, To))
	{
		UE_LOG(LogTemp, Warning, TEXT("QPY: nieznany węzeł krawędzi %s -> %s."), *FromNode.ToString(), *ToNode.ToString());
		return false;
	}
	AdminEdgeCounter++;
	FQPYEdge Edge;
	Edge.Id = FName(*FString::Printf(TEXT("admin_edge_%d"), AdminEdgeCounter));
	Edge.ProgramId = From.ProgramId;
	Edge.FromNode = FromNode;
	Edge.ToNode = ToNode;
	Edge.Type = Type;
	Edge.Weight = 1.0f;
	Edges.Add(Edge);
	RecalculateConflicts();
	RebuildVisualization();
	OnProgramUpdated.Broadcast(false);

	if (!GetCoreEndpoint().IsEmpty())
	{
		TSharedPtr<FJsonObject> Payload = MakeShareable(new FJsonObject());
		Payload->SetStringField(TEXT("actor"), TEXT("Marcus"));
		Payload->SetBoolField(TEXT("admin"), true);
		Payload->SetStringField(TEXT("id"), Edge.Id.ToString());
		Payload->SetStringField(TEXT("program_id"), Edge.ProgramId.ToString());
		Payload->SetStringField(TEXT("from"), FromNode.ToString());
		Payload->SetStringField(TEXT("to"), ToNode.ToString());
		Payload->SetStringField(TEXT("type"), EdgeTypeToName(Type));
		Payload->SetNumberField(TEXT("weight"), Edge.Weight);
		FString Body;
		TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
		FJsonSerializer::Serialize(Payload.ToSharedRef(), Writer);
		SendPostJson(TEXT("/qpy/edge"), Body, &USpatialProgramSubsystem::OnEdgeResponse);
	}
	return true;
}

FString USpatialProgramSubsystem::GetAdminStatusText() const
{
	FString ProgramNames;
	for (const FQPYProgram& Program : Programs)
	{
		if (!ProgramNames.IsEmpty()) ProgramNames += TEXT(", ");
		ProgramNames += Program.Name;
	}
	return FString::Printf(
		TEXT("QPY SPATIAL: %d programów, %d węzłów, %d krawędzi, %d konfliktów. Programy: %s. %s"),
		Programs.Num(), Nodes.Num(), Edges.Num(), Conflicts.Num(), *ProgramNames, *LastEvaluation.Summary);
}

void USpatialProgramSubsystem::SendGet(const FString& Path, void (USpatialProgramSubsystem::*Callback)(FHttpRequestPtr, FHttpResponsePtr, bool))
{
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(GetCoreEndpoint() + Path);
	Request->SetVerb(TEXT("GET"));
	Request->SetHeader(TEXT("Accept"), TEXT("application/json"));
	Request->OnProcessRequestComplete().BindUObject(this, Callback);
	Request->ProcessRequest();
}

void USpatialProgramSubsystem::SendPostJson(const FString& Path, const FString& Body, void (USpatialProgramSubsystem::*Callback)(FHttpRequestPtr, FHttpResponsePtr, bool))
{
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(GetCoreEndpoint() + Path);
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetContentAsString(Body);
	Request->OnProcessRequestComplete().BindUObject(this, Callback);
	Request->ProcessRequest();
}

void USpatialProgramSubsystem::RequestProgramFromCore()
{
	if (GetCoreEndpoint().IsEmpty())
	{
		return;
	}
	SendGet(TEXT("/qpy/program"), &USpatialProgramSubsystem::OnProgramResponse);
}

void USpatialProgramSubsystem::RequestConflictsFromCore()
{
	if (GetCoreEndpoint().IsEmpty())
	{
		RecalculateConflicts();
		return;
	}
	SendGet(TEXT("/qpy/conflicts"), &USpatialProgramSubsystem::OnConflictsResponse);
}

void USpatialProgramSubsystem::RequestEvaluateFromCore(FVector Location, ELastNeonRegion Region, const FQPYEvaluationContext& Context)
{
	if (GetCoreEndpoint().IsEmpty())
	{
		return;
	}
	PendingEvaluationContext = Context;
	PendingEvaluationLocation = Location;

	TSharedPtr<FJsonObject> Payload = MakeShareable(new FJsonObject());
	TSharedPtr<FJsonObject> Position = MakeShareable(new FJsonObject());
	Position->SetNumberField(TEXT("x"), Location.X / MetersToCm);
	Position->SetNumberField(TEXT("y"), Location.Y / MetersToCm);
	Position->SetNumberField(TEXT("z"), Location.Z / MetersToCm);
	Payload->SetObjectField(TEXT("position"), Position);
	Payload->SetStringField(TEXT("region"), RegionToName(Region));
	Payload->SetNumberField(TEXT("projection_horizon_generations"), 5);

	TSharedPtr<FJsonObject> ContextObject = MakeShareable(new FJsonObject());
	ContextObject->SetStringField(TEXT("player"), Context.PlayerName);
	ContextObject->SetNumberField(TEXT("morality"), Context.Morality);
	ContextObject->SetStringField(TEXT("fate_path"), FatePathToName(Context.FatePath));
	ContextObject->SetBoolField(TEXT("seismic_event"), Context.bSeismicEvent);
	ContextObject->SetNumberField(TEXT("magnitude"), Context.Magnitude);
	if (Context.bHasDeed)
	{
		ContextObject->SetStringField(TEXT("deed"),
			StaticEnum<ELastNeonDeed>()->GetNameStringByValue(static_cast<int64>(Context.Deed)));
	}
	if (!Context.SpeciesName.IsEmpty())
	{
		ContextObject->SetStringField(TEXT("species"), Context.SpeciesName);
	}
	Payload->SetObjectField(TEXT("context"), ContextObject);

	FString Body;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
	FJsonSerializer::Serialize(Payload.ToSharedRef(), Writer);
	SendPostJson(TEXT("/qpy/evaluate"), Body, &USpatialProgramSubsystem::OnEvaluateResponse);
}

void USpatialProgramSubsystem::OnProgramResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	if (bWasSuccessful && Response.IsValid() && Response->GetResponseCode() == 200
		&& ParseProgramJson(Response->GetContentAsString()))
	{
		bProgramFromCore = true;
		RecalculateConflicts();
		RebuildVisualization();
		OnProgramUpdated.Broadcast(true);
		PlayerEvaluationTick();
		return;
	}
	UE_LOG(LogTemp, Warning, TEXT("QPY: rdzeń NEON-a nie zwrócił programu; działa program lokalny."));
}

void USpatialProgramSubsystem::OnEvaluateResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	FQPYEvaluation Evaluation;
	if (bWasSuccessful && Response.IsValid() && Response->GetResponseCode() == 200
		&& ParseEvaluationJson(Response->GetContentAsString(), Evaluation))
	{
		LastEvaluation = Evaluation;
		RefreshVisualizationActivity(Evaluation);
		OnEvaluationUpdated.Broadcast(Evaluation);
		if (PendingEvaluationPlayer.IsValid())
		{
			ApplyEvaluationToPlayer(Evaluation, PendingEvaluationPlayer.Get());
		}
	}
}

void USpatialProgramSubsystem::OnNodeResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	if (bWasSuccessful && Response.IsValid() && Response->GetResponseCode() == 200)
	{
		RequestProgramFromCore();
		return;
	}
	UE_LOG(LogTemp, Warning, TEXT("QPY: rdzeń odrzucił węzeł admina; węzeł lokalny pozostaje w programie sesji."));
}

void USpatialProgramSubsystem::OnEdgeResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	if (bWasSuccessful && Response.IsValid() && Response->GetResponseCode() == 200)
	{
		RequestProgramFromCore();
		return;
	}
	UE_LOG(LogTemp, Warning, TEXT("QPY: rdzeń odrzucił krawędź admina; krawędź lokalna pozostaje w programie sesji."));
}

void USpatialProgramSubsystem::OnConflictsResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	TArray<FQPYConflict> CoreConflicts;
	if (bWasSuccessful && Response.IsValid() && Response->GetResponseCode() == 200
		&& ParseConflictsJson(Response->GetContentAsString(), CoreConflicts))
	{
		Conflicts = CoreConflicts;
		OnConflictsUpdated.Broadcast();
		return;
	}
	RecalculateConflicts();
}

bool USpatialProgramSubsystem::ParseProgramJson(const FString& Json)
{
	TSharedPtr<FJsonObject> Root;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return false;
	}

	TArray<FQPYProgram> ParsedPrograms;
	const TArray<TSharedPtr<FJsonValue>>* ProgramValues = nullptr;
	if (Root->TryGetArrayField(TEXT("programs"), ProgramValues))
	{
		for (const TSharedPtr<FJsonValue>& Value : *ProgramValues)
		{
			const TSharedPtr<FJsonObject> Object = Value->AsObject();
			if (!Object.IsValid()) continue;
			FQPYProgram Program;
			Program.Id = FName(*JsonString(Object, TEXT("id")));
			Program.Name = JsonString(Object, TEXT("name"), Program.Id.ToString());
			Program.Domain = DomainFromName(JsonString(Object, TEXT("domain")));
			Program.Description = JsonString(Object, TEXT("description"));
			Program.bEnabled = JsonBool(Object, TEXT("enabled"), true);
			ParsedPrograms.Add(Program);
		}
	}

	TArray<FQPYNode> ParsedNodes;
	const TArray<TSharedPtr<FJsonValue>>* NodeValues = nullptr;
	if (Root->TryGetArrayField(TEXT("nodes"), NodeValues))
	{
		for (const TSharedPtr<FJsonValue>& Value : *NodeValues)
		{
			if (Value->AsObject().IsValid())
			{
				ParsedNodes.Add(ParseNodeJson(Value->AsObject()));
			}
		}
	}

	TArray<FQPYEdge> ParsedEdges;
	const TArray<TSharedPtr<FJsonValue>>* EdgeValues = nullptr;
	if (Root->TryGetArrayField(TEXT("edges"), EdgeValues))
	{
		for (const TSharedPtr<FJsonValue>& Value : *EdgeValues)
		{
			if (Value->AsObject().IsValid())
			{
				ParsedEdges.Add(ParseEdgeJson(Value->AsObject()));
			}
		}
	}

	if (ParsedNodes.IsEmpty())
	{
		return false;
	}
	Programs = ParsedPrograms;
	Nodes = ParsedNodes;
	Edges = ParsedEdges;

	TArray<FQPYConflict> ParsedConflicts;
	const TArray<TSharedPtr<FJsonValue>>* ConflictValues = nullptr;
	if (Root->TryGetArrayField(TEXT("conflicts"), ConflictValues))
	{
		for (const TSharedPtr<FJsonValue>& Value : *ConflictValues)
		{
			if (Value->AsObject().IsValid())
			{
				ParsedConflicts.Add(ParseConflictJson(Value->AsObject()));
			}
		}
		Conflicts = ParsedConflicts;
	}
	return true;
}

FQPYNode USpatialProgramSubsystem::ParseNodeJson(const TSharedPtr<FJsonObject>& Object) const
{
	FQPYNode Node;
	Node.Id = FName(*JsonString(Object, TEXT("id")));
	Node.ProgramId = FName(*JsonString(Object, TEXT("program_id")));
	Node.Name = JsonString(Object, TEXT("name"), Node.Id.ToString());
	Node.Type = NodeTypeFromName(JsonString(Object, TEXT("type")));
	Node.Domain = DomainFromName(JsonString(Object, TEXT("domain")));
	Node.Region = RegionFromName(JsonString(Object, TEXT("region")));
	Node.FieldRadiusCm = static_cast<float>(JsonNumber(Object, TEXT("field_radius_m"), 500.0)) * MetersToCm;
	Node.FieldShape = FieldShapeFromName(JsonString(Object, TEXT("field_shape"), TEXT("cylinder")));
	Node.Priority = FMath::RoundToInt(JsonNumber(Object, TEXT("priority"), 50.0));
	Node.bEnabled = JsonBool(Object, TEXT("enabled"), true);
	Node.Source = JsonString(Object, TEXT("source"), TEXT("NEON"));

	const TSharedPtr<FJsonObject>* PositionObject = nullptr;
	if (Object->TryGetObjectField(TEXT("position"), PositionObject))
	{
		Node.PositionCm = ParsePositionMeters(*PositionObject);
	}

	const TSharedPtr<FJsonObject>* TimeWindowObject = nullptr;
	if (Object->TryGetObjectField(TEXT("time_window"), TimeWindowObject))
	{
		double Number = 0.0;
		Node.TimeWindow.GenerationFrom = (*TimeWindowObject)->TryGetNumberField(TEXT("generation_from"), Number)
			? FMath::RoundToInt(Number) : -1;
		Node.TimeWindow.GenerationTo = (*TimeWindowObject)->TryGetNumberField(TEXT("generation_to"), Number)
			? FMath::RoundToInt(Number) : -1;
		Node.TimeWindow.HourFrom = (*TimeWindowObject)->TryGetNumberField(TEXT("hour_from"), Number)
			? static_cast<float>(Number) : -1.0f;
		Node.TimeWindow.HourTo = (*TimeWindowObject)->TryGetNumberField(TEXT("hour_to"), Number)
			? static_cast<float>(Number) : -1.0f;
		Node.TimeWindow.ProjectionHorizonGenerations = FMath::RoundToInt(
			JsonNumber(*TimeWindowObject, TEXT("projection_horizon_generations"), 5.0));
	}

	auto ParseParameterObject = [&Node](const TSharedPtr<FJsonObject>& Parameters)
	{
		if (!Parameters.IsValid()) return;
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Parameters->Values)
		{
			const FName Key(*Pair.Key);
			if (Pair.Value->Type == EJson::Number)
			{
				Node.NumericParameters.Add(Key, static_cast<float>(Pair.Value->AsNumber()));
			}
			else if (Pair.Value->Type == EJson::String)
			{
				Node.TextParameters.Add(Key, Pair.Value->AsString());
			}
			else if (Pair.Value->Type == EJson::Boolean)
			{
				Node.NumericParameters.Add(Key, Pair.Value->AsBool() ? 1.0f : 0.0f);
			}
		}
	};

	const TSharedPtr<FJsonObject>* ParametersObject = nullptr;
	if (Object->TryGetObjectField(TEXT("parameters"), ParametersObject))
	{
		ParseParameterObject(*ParametersObject);
		Node.Weight = static_cast<float>(JsonNumber(*ParametersObject, TEXT("weight"), JsonNumber(*ParametersObject, TEXT("activity_multiplier"), 1.0)));
		Node.RiskModifier = static_cast<float>(JsonNumber(*ParametersObject, TEXT("risk_modifier"), 1.0));
		Node.WeatherName = JsonString(*ParametersObject, TEXT("weather"));
		Node.SpeciesName = JsonString(*ParametersObject, TEXT("species"));
		const TArray<TSharedPtr<FJsonValue>>* Waypoints = nullptr;
		if ((*ParametersObject)->TryGetArrayField(TEXT("waypoints"), Waypoints))
		{
			Node.WaypointsCm = ParseWaypointsMeters(*Waypoints);
		}
		const TSharedPtr<FJsonObject>* CommandObject = nullptr;
		if ((*ParametersObject)->TryGetObjectField(TEXT("command"), CommandObject))
		{
			Node.Command = JsonString(*CommandObject, TEXT("action"), TEXT("ExecuteSpatialNode"));
			const FString QuestId = JsonString(*CommandObject, TEXT("quest_id"));
			if (!QuestId.IsEmpty()) Node.QuestId = FName(*QuestId);
			if (Node.WeatherName.IsEmpty()) Node.WeatherName = JsonString(*CommandObject, TEXT("weather"));
			if (Node.SpeciesName.IsEmpty()) Node.SpeciesName = JsonString(*CommandObject, TEXT("species"));
			Node.bDestructive = JsonBool(*CommandObject, TEXT("destructive"), false);
		}
		if (const FString* FatePathText = Node.TextParameters.Find(TEXT("fate_path")))
		{
			Node.bHasFatePath = true;
			Node.FatePath = FatePathFromName(*FatePathText);
		}
	}

	const TSharedPtr<FJsonObject>* ConditionObject = nullptr;
	if (Object->TryGetObjectField(TEXT("condition"), ConditionObject))
	{
		ParseParameterObject(*ConditionObject);
		if (const FString* FatePathText = Node.TextParameters.Find(TEXT("fate_path")))
		{
			Node.bHasFatePath = true;
			Node.FatePath = FatePathFromName(*FatePathText);
		}
		if (Node.NumericParameters.Contains(TEXT("qbrain_projection_required")))
		{
			Node.TimeWindow.bRequiresQBRAINForecast = true;
		}
	}

	if (Node.Command == TEXT("ForbidSeismicDestruction"))
	{
		Node.Type = EQPYNodeType::SafetyGuard;
		Node.bSafetyGuard = true;
		Node.RiskModifier = 0.0f;
	}
	if (Node.FieldShape == EQPYFieldShape::PathCorridor && Node.WaypointsCm.IsEmpty())
	{
		Node.WaypointsCm.Add(Node.PositionCm);
	}
	return Node;
}

FQPYEdge USpatialProgramSubsystem::ParseEdgeJson(const TSharedPtr<FJsonObject>& Object) const
{
	FQPYEdge Edge;
	Edge.Id = FName(*JsonString(Object, TEXT("id")));
	Edge.ProgramId = FName(*JsonString(Object, TEXT("program_id")));
	Edge.FromNode = FName(*JsonString(Object, TEXT("from")));
	Edge.ToNode = FName(*JsonString(Object, TEXT("to")));
	Edge.Type = EdgeTypeFromName(JsonString(Object, TEXT("type")));
	Edge.Weight = static_cast<float>(JsonNumber(Object, TEXT("weight"), 1.0));
	const TSharedPtr<FJsonObject>* GeometryObject = nullptr;
	if (Object->TryGetObjectField(TEXT("geometry"), GeometryObject))
	{
		const TArray<TSharedPtr<FJsonValue>>* Waypoints = nullptr;
		if ((*GeometryObject)->TryGetArrayField(TEXT("waypoints"), Waypoints))
		{
			Edge.WaypointsCm = ParseWaypointsMeters(*Waypoints);
		}
	}
	return Edge;
}

FQPYConflict USpatialProgramSubsystem::ParseConflictJson(const TSharedPtr<FJsonObject>& Object) const
{
	FQPYConflict Conflict;
	Conflict.Id = FName(*JsonString(Object, TEXT("id")));
	Conflict.Kind = JsonString(Object, TEXT("kind"));
	Conflict.Severity = JsonString(Object, TEXT("severity"));
	Conflict.Description = JsonString(Object, TEXT("description"));
	Conflict.Recommendation = JsonString(Object, TEXT("recommendation"));
	Conflict.Resolution = JsonString(Object, TEXT("resolution"));
	const TArray<TSharedPtr<FJsonValue>>* NodeValues = nullptr;
	if (Object->TryGetArrayField(TEXT("nodes"), NodeValues))
	{
		for (const TSharedPtr<FJsonValue>& Value : *NodeValues)
		{
			Conflict.NodeIds.Add(FName(*Value->AsString()));
		}
	}
	return Conflict;
}

FQPYCommand USpatialProgramSubsystem::ParseCommandJson(const TSharedPtr<FJsonObject>& Object) const
{
	FQPYCommand Command;
	Command.NodeId = FName(*JsonString(Object, TEXT("node_id")));
	Command.Domain = DomainFromName(JsonString(Object, TEXT("domain")));
	Command.Command = JsonString(Object, TEXT("action"), TEXT("ExecuteSpatialNode"));
	Command.Region = RegionFromName(JsonString(Object, TEXT("region")));
	Command.Strength = static_cast<float>(JsonNumber(Object, TEXT("field_strength")));
	Command.Signal = static_cast<float>(JsonNumber(Object, TEXT("signal")));
	const FString QuestId = JsonString(Object, TEXT("quest_id"));
	if (!QuestId.IsEmpty()) Command.QuestId = FName(*QuestId);

	const TSharedPtr<FJsonObject>* ParametersObject = nullptr;
	if (Object->TryGetObjectField(TEXT("parameters"), ParametersObject))
	{
		Command.WeatherName = JsonString(*ParametersObject, TEXT("weather"), JsonString(Object, TEXT("weather")));
		Command.SpeciesName = JsonString(*ParametersObject, TEXT("species"), JsonString(Object, TEXT("species")));
		Command.Weight = static_cast<float>(JsonNumber(*ParametersObject, TEXT("weight"), JsonNumber(*ParametersObject, TEXT("activity_multiplier"), 1.0)));
		Command.RiskModifier = static_cast<float>(JsonNumber(*ParametersObject, TEXT("risk_modifier"), 1.0));
		const TArray<TSharedPtr<FJsonValue>>* Waypoints = nullptr;
		if ((*ParametersObject)->TryGetArrayField(TEXT("waypoints"), Waypoints))
		{
			Command.WaypointsCm = ParseWaypointsMeters(*Waypoints);
		}
	}
	return Command;
}

bool USpatialProgramSubsystem::ParseEvaluationJson(const FString& Json, FQPYEvaluation& OutEvaluation) const
{
	TSharedPtr<FJsonObject> Root;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid() || !JsonBool(Root, TEXT("ok"), false))
	{
		return false;
	}
	OutEvaluation = FQPYEvaluation();
	OutEvaluation.bAvailable = true;
	OutEvaluation.bFromCore = true;
	OutEvaluation.Region = RegionFromName(JsonString(Root, TEXT("region")));
	const TSharedPtr<FJsonObject>* PositionObject = nullptr;
	if (Root->TryGetObjectField(TEXT("position"), PositionObject))
	{
		OutEvaluation.PositionCm = ParsePositionMeters(*PositionObject);
	}
	OutEvaluation.TimeContext = GetQBRAINTimeContext(OutEvaluation.Region);
	const TSharedPtr<FJsonObject>* TimeObject = nullptr;
	if (Root->TryGetObjectField(TEXT("time_context"), TimeObject))
	{
		OutEvaluation.TimeContext.Generation = FMath::RoundToInt(JsonNumber(*TimeObject, TEXT("generation"), OutEvaluation.TimeContext.Generation));
		OutEvaluation.TimeContext.Hour = static_cast<float>(JsonNumber(*TimeObject, TEXT("hour"), OutEvaluation.TimeContext.Hour));
		OutEvaluation.TimeContext.HorizonGenerations = FMath::RoundToInt(JsonNumber(*TimeObject, TEXT("projection_horizon_generations"), 5.0));
	}

	const TArray<TSharedPtr<FJsonValue>>* ActiveValues = nullptr;
	if (Root->TryGetArrayField(TEXT("active_nodes"), ActiveValues))
	{
		for (const TSharedPtr<FJsonValue>& Value : *ActiveValues)
		{
			if (Value->AsObject().IsValid())
			{
				OutEvaluation.ActiveNodeIds.Add(FName(*JsonString(Value->AsObject(), TEXT("id"))));
			}
		}
	}
	const TArray<TSharedPtr<FJsonValue>>* CommandValues = nullptr;
	if (Root->TryGetArrayField(TEXT("commands"), CommandValues))
	{
		for (const TSharedPtr<FJsonValue>& Value : *CommandValues)
		{
			if (!Value->AsObject().IsValid()) continue;
			FQPYCommand Command = ParseCommandJson(Value->AsObject());
			OutEvaluation.Commands.Add(Command);
			if (Command.Command == TEXT("OfferQuest") && Command.QuestId != NAME_None)
			{
				OutEvaluation.QuestIds.AddUnique(Command.QuestId);
			}
			if (Command.Domain == EQPYDomain::Migration && !Command.WaypointsCm.IsEmpty())
			{
				OutEvaluation.MigrationRoutes.Add(Command);
			}
		}
	}

	const TSharedPtr<FJsonObject>* OutputsObject = nullptr;
	if (Root->TryGetObjectField(TEXT("system_outputs"), OutputsObject))
	{
		const TSharedPtr<FJsonObject>* SeismicObject = nullptr;
		if ((*OutputsObject)->TryGetObjectField(TEXT("seismic"), SeismicObject))
		{
			OutEvaluation.SeismicRiskModifier = static_cast<float>(JsonNumber(*SeismicObject, TEXT("risk_modifier"), 1.0));
			OutEvaluation.bSeismicDestructionAllowed = JsonBool(*SeismicObject, TEXT("destruction_allowed"), false);
		}
		const TSharedPtr<FJsonObject>* WeatherObject = nullptr;
		if ((*OutputsObject)->TryGetObjectField(TEXT("weather"), WeatherObject))
		{
			const TSharedPtr<FJsonObject>* WeightsObject = nullptr;
			if ((*WeatherObject)->TryGetObjectField(TEXT("weights"), WeightsObject))
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*WeightsObject)->Values)
				{
					if (Pair.Value->Type == EJson::Number)
					{
						OutEvaluation.WeatherWeights.Add(FName(*Pair.Key), static_cast<float>(Pair.Value->AsNumber()));
					}
				}
			}
		}
		const TSharedPtr<FJsonObject>* FateObject = nullptr;
		if ((*OutputsObject)->TryGetObjectField(TEXT("fate"), FateObject))
		{
			const TArray<TSharedPtr<FJsonValue>>* QuestValues = nullptr;
			if ((*FateObject)->TryGetArrayField(TEXT("quest_ids"), QuestValues))
			{
				for (const TSharedPtr<FJsonValue>& Value : *QuestValues)
				{
					OutEvaluation.QuestIds.AddUnique(FName(*Value->AsString()));
				}
			}
		}
	}

	const TArray<TSharedPtr<FJsonValue>>* ConflictValues = nullptr;
	if (Root->TryGetArrayField(TEXT("conflicts"), ConflictValues))
	{
		for (const TSharedPtr<FJsonValue>& Value : *ConflictValues)
		{
			if (Value->AsObject().IsValid())
			{
				OutEvaluation.Conflicts.Add(ParseConflictJson(Value->AsObject()));
			}
		}
	}
	OutEvaluation.Summary = FString::Printf(
		TEXT("QPY SPATIAL (rdzeń NEON-a): %d aktywnych węzłów w regionie %s."),
		OutEvaluation.ActiveNodeIds.Num(), *GetLastNeonRegionDisplayName(OutEvaluation.Region));
	return true;
}

bool USpatialProgramSubsystem::ParseConflictsJson(const FString& Json, TArray<FQPYConflict>& OutConflicts) const
{
	TSharedPtr<FJsonObject> Root;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return false;
	}
	OutConflicts.Reset();
	const TArray<TSharedPtr<FJsonValue>>* ConflictValues = nullptr;
	if (!Root->TryGetArrayField(TEXT("conflicts"), ConflictValues))
	{
		return false;
	}
	for (const TSharedPtr<FJsonValue>& Value : *ConflictValues)
	{
		if (Value->AsObject().IsValid())
		{
			OutConflicts.Add(ParseConflictJson(Value->AsObject()));
		}
	}
	return true;
}

ELastNeonRegion USpatialProgramSubsystem::RegionFromName(const FString& Name)
{
	const int64 Value = StaticEnum<ELastNeonRegion>()->GetValueByNameString(Name);
	return Value == INDEX_NONE ? ELastNeonRegion::BielskoBiala : static_cast<ELastNeonRegion>(Value);
}

FString USpatialProgramSubsystem::RegionToName(ELastNeonRegion Region)
{
	return StaticEnum<ELastNeonRegion>()->GetNameStringByValue(static_cast<int64>(Region));
}

EQPYNodeType USpatialProgramSubsystem::NodeTypeFromName(const FString& Name)
{
	if (Name == TEXT("sensor")) return EQPYNodeType::Sensor;
	if (Name == TEXT("field")) return EQPYNodeType::Field;
	if (Name == TEXT("gate")) return EQPYNodeType::Gate;
	if (Name == TEXT("action")) return EQPYNodeType::Action;
	if (Name == TEXT("path")) return EQPYNodeType::Path;
	if (Name == TEXT("forecast")) return EQPYNodeType::Forecast;
	if (Name == TEXT("memory")) return EQPYNodeType::Memory;
	if (Name == TEXT("quest")) return EQPYNodeType::Quest;
	if (Name == TEXT("safety_guard")) return EQPYNodeType::SafetyGuard;
	return EQPYNodeType::Rule;
}

FString USpatialProgramSubsystem::NodeTypeToName(EQPYNodeType Type)
{
	switch (Type)
	{
	case EQPYNodeType::Sensor: return TEXT("sensor");
	case EQPYNodeType::Field: return TEXT("field");
	case EQPYNodeType::Gate: return TEXT("gate");
	case EQPYNodeType::Action: return TEXT("action");
	case EQPYNodeType::Path: return TEXT("path");
	case EQPYNodeType::Forecast: return TEXT("forecast");
	case EQPYNodeType::Memory: return TEXT("memory");
	case EQPYNodeType::Quest: return TEXT("quest");
	case EQPYNodeType::SafetyGuard: return TEXT("field");
	case EQPYNodeType::Rule:
	default: return TEXT("rule");
	}
}

EQPYDomain USpatialProgramSubsystem::DomainFromName(const FString& Name)
{
	if (Name == TEXT("seismic")) return EQPYDomain::Seismic;
	if (Name == TEXT("migration")) return EQPYDomain::Migration;
	if (Name == TEXT("fate")) return EQPYDomain::Fate;
	if (Name == TEXT("weather")) return EQPYDomain::Weather;
	if (Name == TEXT("qbrain")) return EQPYDomain::QBRAINTime;
	if (Name == TEXT("evolution")) return EQPYDomain::Evolution;
	if (Name == TEXT("portal")) return EQPYDomain::Portal;
	if (Name == TEXT("admin")) return EQPYDomain::Admin;
	return EQPYDomain::Generic;
}

FString USpatialProgramSubsystem::DomainToName(EQPYDomain Domain)
{
	switch (Domain)
	{
	case EQPYDomain::Seismic: return TEXT("seismic");
	case EQPYDomain::Migration: return TEXT("migration");
	case EQPYDomain::Fate: return TEXT("fate");
	case EQPYDomain::Weather: return TEXT("weather");
	case EQPYDomain::QBRAINTime: return TEXT("qbrain");
	case EQPYDomain::Evolution: return TEXT("evolution");
	case EQPYDomain::Portal: return TEXT("portal");
	case EQPYDomain::Admin: return TEXT("admin");
	case EQPYDomain::Generic:
	default: return TEXT("generic");
	}
}

EQPYFieldShape USpatialProgramSubsystem::FieldShapeFromName(const FString& Name)
{
	if (Name == TEXT("sphere")) return EQPYFieldShape::Sphere;
	if (Name == TEXT("box")) return EQPYFieldShape::Box;
	if (Name == TEXT("path_corridor")) return EQPYFieldShape::PathCorridor;
	return EQPYFieldShape::Cylinder;
}

FString USpatialProgramSubsystem::FieldShapeToName(EQPYFieldShape Shape)
{
	switch (Shape)
	{
	case EQPYFieldShape::Sphere: return TEXT("sphere");
	case EQPYFieldShape::Box: return TEXT("box");
	case EQPYFieldShape::PathCorridor: return TEXT("path_corridor");
	case EQPYFieldShape::Cylinder:
	default: return TEXT("cylinder");
	}
}

EQPYEdgeType USpatialProgramSubsystem::EdgeTypeFromName(const FString& Name)
{
	if (Name == TEXT("data_flow")) return EQPYEdgeType::DataFlow;
	if (Name == TEXT("path")) return EQPYEdgeType::Path;
	if (Name == TEXT("inhibits")) return EQPYEdgeType::Inhibits;
	if (Name == TEXT("amplifies")) return EQPYEdgeType::Amplifies;
	if (Name == TEXT("triggers")) return EQPYEdgeType::Triggers;
	if (Name == TEXT("requires")) return EQPYEdgeType::Requires;
	return EQPYEdgeType::DecisionFlow;
}

FString USpatialProgramSubsystem::EdgeTypeToName(EQPYEdgeType Type)
{
	switch (Type)
	{
	case EQPYEdgeType::DataFlow: return TEXT("data_flow");
	case EQPYEdgeType::Path: return TEXT("path");
	case EQPYEdgeType::Inhibits: return TEXT("inhibits");
	case EQPYEdgeType::Amplifies: return TEXT("amplifies");
	case EQPYEdgeType::Triggers: return TEXT("triggers");
	case EQPYEdgeType::Requires: return TEXT("requires");
	case EQPYEdgeType::DecisionFlow:
	default: return TEXT("decision_flow");
	}
}

EFatePath USpatialProgramSubsystem::FatePathFromName(const FString& Name)
{
	if (Name == TEXT("Pure")) return EFatePath::Pure;
	if (Name == TEXT("Guilty")) return EFatePath::Guilty;
	return EFatePath::Neutral;
}

FString USpatialProgramSubsystem::FatePathToName(EFatePath Path)
{
	switch (Path)
	{
	case EFatePath::Pure: return TEXT("Pure");
	case EFatePath::Guilty: return TEXT("Guilty");
	case EFatePath::Neutral:
	default: return TEXT("Neutral");
	}
}

FVector USpatialProgramSubsystem::ParsePositionMeters(const TSharedPtr<FJsonObject>& Object)
{
	if (!Object.IsValid())
	{
		return FVector::ZeroVector;
	}
	return FVector(
		static_cast<float>(JsonNumber(Object, TEXT("x"))) * MetersToCm,
		static_cast<float>(JsonNumber(Object, TEXT("y"))) * MetersToCm,
		static_cast<float>(JsonNumber(Object, TEXT("z"))) * MetersToCm);
}

TArray<FVector> USpatialProgramSubsystem::ParseWaypointsMeters(const TArray<TSharedPtr<FJsonValue>>& Values)
{
	TArray<FVector> Result;
	for (const TSharedPtr<FJsonValue>& Value : Values)
	{
		if (Value->AsObject().IsValid())
		{
			Result.Add(ParsePositionMeters(Value->AsObject()));
		}
	}
	return Result;
}
