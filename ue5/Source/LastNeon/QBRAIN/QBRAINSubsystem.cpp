#include "QBRAIN/QBRAINSubsystem.h"
#include "NeonWorldSubsystem.h"
#include "FateComponent.h"
#include "HttpModule.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	struct FQBRAINLocalMetrics
	{
		float MeanFitness = 1.0f;
		float MinFitness = 1.0f;
		float MaxFitness = 1.0f;
		float LeaderGap = 0.0f;
		float AverageDanger = 0.0f;
		float SeismicHomeRisk = 0.0f;
		float Instability = 0.0f;
		float Risk = 0.0f;
		float Utility = 0.0f;
		int32 CriticalSpeciesCount = 0;
	};

	FQBRAINLocalMetrics CalculateLocalMetrics(
		const TArray<FNeonSpeciesState>& Species,
		const TArray<FNeonRegionState>& Regions,
		int32 RegionChangeTotal)
	{
		FQBRAINLocalMetrics Metrics;
		float SumFitness = 0.0f;
		Metrics.MinFitness = Species.IsEmpty() ? 1.0f : FLT_MAX;
		Metrics.MaxFitness = Species.IsEmpty() ? 1.0f : -FLT_MAX;
		int32 WeakCount = 0;
		TSet<FString> UniqueTraits;
		for (const FNeonSpeciesState& S : Species)
		{
			SumFitness += S.Fitness;
			Metrics.MinFitness = FMath::Min(Metrics.MinFitness, S.Fitness);
			Metrics.MaxFitness = FMath::Max(Metrics.MaxFitness, S.Fitness);
			WeakCount += S.Fitness < 0.7f ? 1 : 0;
			Metrics.CriticalSpeciesCount += S.Fitness < 0.45f ? 1 : 0;
			for (const FString& Trait : S.Traits)
			{
				UniqueTraits.Add(Trait);
			}
		}
		Metrics.MeanFitness = Species.IsEmpty() ? 1.0f : SumFitness / Species.Num();
		if (Species.IsEmpty())
		{
			Metrics.MinFitness = 1.0f;
			Metrics.MaxFitness = 1.0f;
		}
		Metrics.LeaderGap = Metrics.MaxFitness - Metrics.MeanFitness;

		float SumNeon = 0.0f;
		float SumMagic = 0.0f;
		float SumDanger = 0.0f;
		float SumVegetation = 0.0f;
		int32 HighDangerCount = 0;
		int32 SeismicCount = 0;
		float SeismicRiskSum = 0.0f;
		for (const FNeonRegionState& R : Regions)
		{
			SumNeon += R.NeonLevel;
			SumMagic += R.MagicLevel;
			SumDanger += R.Danger;
			SumVegetation += R.Vegetation;
			HighDangerCount += R.Danger >= 7 ? 1 : 0;
			if (R.SeismicActivity > 0)
			{
				SeismicCount++;
				SeismicRiskSum += (R.SeismicActivity / 10.0f)
					* (0.45f + R.Danger / 25.0f + (10 - R.Vegetation) / 40.0f);
			}
		}
		const float RegionCount = FMath::Max(1, Regions.Num());
		const float AvgNeon = SumNeon / RegionCount;
		const float AvgMagic = SumMagic / RegionCount;
		const float AvgVegetation = SumVegetation / RegionCount;
		Metrics.AverageDanger = SumDanger / RegionCount;
		Metrics.SeismicHomeRisk = SeismicCount > 0
			? FMath::Clamp(SeismicRiskSum / SeismicCount, 0.0f, 1.0f) : 0.0f;
		const float ChangeInstability = FMath::Clamp(
			RegionChangeTotal / FMath::Max(1.0f, RegionCount * 4.0f), 0.0f, 1.0f);
		Metrics.Instability = FMath::Clamp(
			ChangeInstability * 0.62f + (HighDangerCount / RegionCount) * 0.38f, 0.0f, 1.0f);
		float ExtinctionRisk = FMath::Clamp((0.7f - Metrics.MinFitness) / 0.4f, 0.0f, 1.0f);
		if (Metrics.CriticalSpeciesCount > 0)
		{
			ExtinctionRisk = FMath::Max(ExtinctionRisk, 0.82f);
		}
		const float LeaderRisk = FMath::Clamp((Metrics.LeaderGap - 0.25f) / 0.55f, 0.0f, 1.0f);
		Metrics.Risk = FMath::Clamp(
			ExtinctionRisk * 0.34f + Metrics.Instability * 0.24f + Metrics.SeismicHomeRisk * 0.20f
			+ LeaderRisk * 0.12f + (Metrics.AverageDanger / 10.0f) * 0.10f,
			0.0f, 1.0f);
		const float Diversity = FMath::Clamp(Species.Num() / 8.0f + UniqueTraits.Num() / 24.0f, 0.0f, 1.25f);
		Metrics.Utility =
			Metrics.MeanFitness * 1.7f + Metrics.MinFitness * 1.4f + Diversity * 0.45f
			- WeakCount * 0.55f - Metrics.LeaderGap * 0.65f - Metrics.AverageDanger * 0.10f
			- Metrics.SeismicHomeRisk * 0.80f - Metrics.Instability * 0.90f
			+ AvgMagic * 0.025f + AvgVegetation * 0.02f;
		(void)AvgNeon;
		return Metrics;
	}

	void ShiftSeismicLocal(TArray<FNeonRegionState>& Regions, FRandomStream& Stream)
	{
		auto IsAlwaysSafe = [](ELastNeonRegion Region)
		{
			return Region == ELastNeonRegion::BielskoBiala || Region == ELastNeonRegion::Wroclaw;
		};
		for (FNeonRegionState& R : Regions)
		{
			if (IsAlwaysSafe(R.Region))
			{
				R.SeismicActivity = 0;
				continue;
			}
			if (R.SeismicActivity > 0)
			{
				R.SeismicActivity = FMath::Clamp(R.SeismicActivity + Stream.RandRange(-1, 1), 0, 10);
			}
			else if (Stream.FRand() < 0.05f)
			{
				R.SeismicActivity = Stream.RandRange(1, 3);
			}
		}
		auto CountSeismic = [&Regions]()
		{
			int32 Count = 0;
			for (const FNeonRegionState& R : Regions)
			{
				Count += R.SeismicActivity > 0 ? 1 : 0;
			}
			return Count;
		};
		const int32 MaxSeismic = FMath::Max(1, Regions.Num() / 3);
		while (CountSeismic() > MaxSeismic)
		{
			FNeonRegionState* Weakest = nullptr;
			for (FNeonRegionState& R : Regions)
			{
				if (R.SeismicActivity > 0 && (!Weakest || R.SeismicActivity < Weakest->SeismicActivity))
				{
					Weakest = &R;
				}
			}
			if (!Weakest)
			{
				break;
			}
			Weakest->SeismicActivity = 0;
		}
		if (CountSeismic() == 0)
		{
			FNeonRegionState* MostDangerous = nullptr;
			for (FNeonRegionState& R : Regions)
			{
				if (!IsAlwaysSafe(R.Region) && (!MostDangerous || R.Danger > MostDangerous->Danger))
				{
					MostDangerous = &R;
				}
			}
			if (MostDangerous)
			{
				MostDangerous->SeismicActivity = 2;
			}
		}
	}

	const FQBRAINVariantProjection* FindRecommendedProjection(
		const TArray<FQBRAINVariantProjection>& Projections,
		EQBRAINVariant& OutVariant,
		bool& bOutForced)
	{
		const FQBRAINVariantProjection* Best = nullptr;
		for (const FQBRAINVariantProjection& P : Projections)
		{
			if (!P.bRejected && (!Best || P.DecisionScore > Best->DecisionScore))
			{
				Best = &P;
			}
		}
		bOutForced = false;
		if (!Best)
		{
			bOutForced = true;
			for (const FQBRAINVariantProjection& P : Projections)
			{
				if (!Best || P.MaxRisk < Best->MaxRisk
					|| (FMath::IsNearlyEqual(P.MaxRisk, Best->MaxRisk) && P.DecisionScore > Best->DecisionScore))
				{
					Best = &P;
				}
			}
		}
		if (Best)
		{
			OutVariant = Best->Variant;
		}
		return Best;
	}

	FString VariantDisplayName(EQBRAINVariant Variant)
	{
		switch (Variant)
		{
		case EQBRAINVariant::Gentle: return TEXT("łagodny");
		case EQBRAINVariant::Bold: return TEXT("odważny");
		case EQBRAINVariant::Balanced:
		default: return TEXT("zrównoważony");
		}
	}
}

void UQBRAINSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UNeonWorldSubsystem>();
	RefreshLocalAdminTimeline();
}

UNeonWorldSubsystem* UQBRAINSubsystem::GetNeon() const
{
	return GetGameInstance() ? GetGameInstance()->GetSubsystem<UNeonWorldSubsystem>() : nullptr;
}

FString UQBRAINSubsystem::GetCoreEndpoint() const
{
	if (UNeonWorldSubsystem* Neon = GetNeon())
	{
		return Neon->NeonCoreEndpoint;
	}
	return FString();
}

void UQBRAINSubsystem::SendGet(const FString& Path, void (UQBRAINSubsystem::*Callback)(FHttpRequestPtr, FHttpResponsePtr, bool))
{
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(GetCoreEndpoint() + Path);
	Request->SetVerb(TEXT("GET"));
	Request->SetHeader(TEXT("Accept"), TEXT("application/json"));
	Request->OnProcessRequestComplete().BindUObject(this, Callback);
	Request->ProcessRequest();
}

void UQBRAINSubsystem::SendPostJson(const FString& Path, const FString& Body, void (UQBRAINSubsystem::*Callback)(FHttpRequestPtr, FHttpResponsePtr, bool))
{
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(GetCoreEndpoint() + Path);
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetContentAsString(Body);
	Request->OnProcessRequestComplete().BindUObject(this, Callback);
	Request->ProcessRequest();
}

void UQBRAINSubsystem::RequestTimeline(int32 Limit)
{
	if (GetCoreEndpoint().IsEmpty())
	{
		RefreshLocalAdminTimeline();
		return;
	}
	SendGet(FString::Printf(TEXT("/qbrain/timeline?limit=%d"), FMath::Clamp(Limit, 1, 240)),
		&UQBRAINSubsystem::OnTimelineResponse);
}

void UQBRAINSubsystem::RequestProjection(int32 Generations)
{
	PendingProjectionGenerations = FMath::Clamp(Generations, 1, 25);
	if (GetCoreEndpoint().IsEmpty())
	{
		BuildLocalProjection(PendingProjectionGenerations);
		return;
	}
	TSharedPtr<FJsonObject> Payload = MakeShareable(new FJsonObject());
	Payload->SetNumberField(TEXT("generations"), PendingProjectionGenerations);
	FString Body;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
	FJsonSerializer::Serialize(Payload.ToSharedRef(), Writer);
	SendPostJson(TEXT("/qbrain/project"), Body, &UQBRAINSubsystem::OnProjectionResponse);
}

void UQBRAINSubsystem::RequestForecast(int32 HorizonGenerations, int32 HorizonDays)
{
	PendingForecastGenerations = FMath::Clamp(HorizonGenerations, 1, 25);
	PendingForecastDays = FMath::Clamp(HorizonDays, 1, 31);
	if (GetCoreEndpoint().IsEmpty())
	{
		BuildLocalForecast(PendingForecastGenerations, PendingForecastDays);
		return;
	}
	SendGet(FString::Printf(TEXT("/qbrain/forecast?horizon_generations=%d&horizon_days=%d"),
		PendingForecastGenerations, PendingForecastDays), &UQBRAINSubsystem::OnForecastResponse);
}

void UQBRAINSubsystem::SimulateDeed(const FString& PlayerName, ELastNeonDeed Deed, ELastNeonRegion Region, float CurrentMorality, int32 Generations)
{
	PendingDeedSimulation = FQBRAINDeedSimulation();
	PendingDeedSimulation.Player = PlayerName;
	PendingDeedSimulation.Deed = Deed;
	PendingDeedSimulation.Region = Region;
	PendingDeedSimulation.MoralityBefore = CurrentMorality;

	if (GetCoreEndpoint().IsEmpty())
	{
		LastDeedSimulation = SimulateDeedLocal(PlayerName, Deed, Region, CurrentMorality, Generations);
		OnDeedSimulationReady.Broadcast(LastDeedSimulation);
		return;
	}

	TSharedPtr<FJsonObject> Payload = MakeShareable(new FJsonObject());
	Payload->SetStringField(TEXT("player"), PlayerName);
	Payload->SetStringField(TEXT("deed"), StaticEnum<ELastNeonDeed>()->GetNameStringByValue(static_cast<int64>(Deed)));
	Payload->SetStringField(TEXT("region"), StaticEnum<ELastNeonRegion>()->GetNameStringByValue(static_cast<int64>(Region)));
	Payload->SetNumberField(TEXT("morality"), CurrentMorality);
	Payload->SetNumberField(TEXT("generations"), FMath::Clamp(Generations, 1, 25));
	FString Body;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
	FJsonSerializer::Serialize(Payload.ToSharedRef(), Writer);
	SendPostJson(TEXT("/qbrain/simulate-deed"), Body, &UQBRAINSubsystem::OnDeedSimulationResponse);
}

void UQBRAINSubsystem::OnTimelineResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	TArray<FQBRAINAdminTimelinePoint> Points;
	if (bWasSuccessful && Response.IsValid() && Response->GetResponseCode() == 200
		&& ParseTimelineJson(Response->GetContentAsString(), Points))
	{
		AdminTimelinePoints = Points;
		RefreshLocalAdminTimeline();
		return;
	}
	RefreshLocalAdminTimeline();
}

void UQBRAINSubsystem::OnProjectionResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	TArray<FQBRAINVariantProjection> Projections;
	EQBRAINVariant Recommended = EQBRAINVariant::Balanced;
	FString Reason;
	if (bWasSuccessful && Response.IsValid() && Response->GetResponseCode() == 200
		&& ParseProjectionJson(Response->GetContentAsString(), Projections, Recommended, Reason))
	{
		LastProjections = Projections;
		RecommendedVariant = Recommended;
		LastDecisionReason = Reason;
		for (const FQBRAINVariantProjection& P : LastProjections)
		{
			if (P.Variant == RecommendedVariant)
			{
				OnProjectionUpdated.Broadcast(P);
				break;
			}
		}
		RefreshLocalAdminTimeline();
		return;
	}
	BuildLocalProjection(PendingProjectionGenerations);
}

void UQBRAINSubsystem::OnForecastResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	FQBRAINForecast Forecast;
	if (bWasSuccessful && Response.IsValid() && Response->GetResponseCode() == 200
		&& ParseForecastJson(Response->GetContentAsString(), Forecast))
	{
		LastForecast = Forecast;
		RecommendedVariant = Forecast.RecommendedVariant;
		LastDecisionReason = Forecast.DecisionReason;
		OnForecastUpdated.Broadcast(LastForecast);
		RefreshLocalAdminTimeline();
		return;
	}
	BuildLocalForecast(PendingForecastGenerations, PendingForecastDays);
}

void UQBRAINSubsystem::OnDeedSimulationResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	FQBRAINDeedSimulation Simulation;
	if (bWasSuccessful && Response.IsValid() && Response->GetResponseCode() == 200
		&& ParseDeedSimulationJson(Response->GetContentAsString(), Simulation))
	{
		LastDeedSimulation = Simulation;
		OnDeedSimulationReady.Broadcast(LastDeedSimulation);
		return;
	}
	LastDeedSimulation = SimulateDeedLocal(
		PendingDeedSimulation.Player,
		PendingDeedSimulation.Deed,
		PendingDeedSimulation.Region,
		PendingDeedSimulation.MoralityBefore,
		5);
	OnDeedSimulationReady.Broadcast(LastDeedSimulation);
}

int32 UQBRAINSubsystem::ChooseEvolutionVariantLocal(int32 Generations, FString& OutReason)
{
	BuildLocalProjection(Generations);
	OutReason = LastDecisionReason;
	return IndexFromVariant(RecommendedVariant);
}

TArray<FQBRAINVariantProjection> UQBRAINSubsystem::BuildLocalProjection(int32 Generations)
{
	Generations = FMath::Clamp(Generations, 1, 25);
	UNeonWorldSubsystem* Neon = GetNeon();
	if (!Neon)
	{
		return LastProjections;
	}
	const FDateTime Now = FDateTime::Now();
	const int32 BaseSeed = Now.GetYear() * 10000 + Now.GetMonth() * 100 + Now.GetDay()
		+ (Neon->WorldGeneration + 1) * 7919;

	LastProjections.Reset();
	for (int32 Index = 0; Index < 3; ++Index)
	{
		LastProjections.Add(SimulateVariantLocal(
			VariantFromIndex(Index), Neon->Species, Neon->Regions,
			Generations, Neon->WorldGeneration, BaseSeed));
	}
	bool bForced = false;
	const FQBRAINVariantProjection* Recommended = FindRecommendedProjection(
		LastProjections, RecommendedVariant, bForced);
	if (Recommended)
	{
		LastDecisionReason = FString::Printf(
			TEXT("Q-BRAIN 4D porównał trajektorie %d pokoleń. Wariant %s ma wynik decyzyjny %.2f, maksymalne ryzyko %.2f i minimalny fitness %.2f.%s"),
			Generations,
			*VariantDisplayName(Recommended->Variant),
			Recommended->DecisionScore,
			Recommended->MaxRisk,
			Recommended->MinFitness,
			bForced ? TEXT(" Wszystkie warianty przekroczyły próg bezpieczeństwa; wybrano najmniejsze ryzyko.") : TEXT(""));
		OnProjectionUpdated.Broadcast(*Recommended);
	}
	RefreshLocalAdminTimeline();
	return LastProjections;
}

FQBRAINForecast UQBRAINSubsystem::BuildLocalForecast(int32 HorizonGenerations, int32 HorizonDays)
{
	BuildLocalProjection(HorizonGenerations);
	LastForecast = BuildForecastFromProjection(
		LastProjections, RecommendedVariant, LastDecisionReason,
		HorizonGenerations, HorizonDays, false);
	OnForecastUpdated.Broadcast(LastForecast);
	RefreshLocalAdminTimeline();
	return LastForecast;
}

FQBRAINVariantProjection UQBRAINSubsystem::SimulateVariantLocal(
	EQBRAINVariant Variant,
	const TArray<FNeonSpeciesState>& StartSpecies,
	const TArray<FNeonRegionState>& StartRegions,
	int32 Generations,
	int32 StartGeneration,
	int32 BaseSeed) const
{
	FQBRAINVariantProjection Result;
	Result.Variant = Variant;
	TArray<FNeonSpeciesState> Species = StartSpecies;
	TArray<FNeonRegionState> Regions = StartRegions;
	FRandomStream Stream(BaseSeed + IndexFromVariant(Variant) * 100003);
	const float Scale = MutationScale(Variant);

	static const TArray<FString> TraitPool = {
		TEXT("odporność na mróz"), TEXT("cichy krok"), TEXT("kamuflaż neonowy"),
		TEXT("świetlista aura"), TEXT("szybka regeneracja"), TEXT("wrażliwość na magię")
	};
	static const TArray<FString> NewSpeciesPool = {
		TEXT("Kruk runiczny"), TEXT("Neonowy jeleń"), TEXT("Rdzawy pająk"), TEXT("Mglisty upiór")
	};
	static const TArray<FString> EventPool = {
		TEXT("Burza neonowa"), TEXT("Przebudzenie run"), TEXT("Migracja stworzeń"),
		TEXT("Anomalia magiczna"), TEXT("Cisza po upadku")
	};

	float DiscountedUtility = 0.0f;
	float MaxRisk = 0.0f;
	float MinFitness = FLT_MAX;
	float UncertaintySum = 0.0f;
	bool bCritical = false;

	for (int32 Step = 1; Step <= Generations; ++Step)
	{
		const int32 ProjectedGeneration = StartGeneration + Step;
		const FDateTime StepDate = FDateTime::Now().GetDate() + FTimespan(Step - 1, 0, 0, 0);
		const bool bWinter = StepDate.GetMonth() == 12 || StepDate.GetMonth() == 1 || StepDate.GetMonth() == 2;

		FString LeaderName;
		float LeaderFitness = -FLT_MAX;
		for (const FNeonSpeciesState& S : Species)
		{
			if (S.Fitness > LeaderFitness)
			{
				LeaderFitness = S.Fitness;
				LeaderName = S.Name;
			}
		}

		for (FNeonSpeciesState& S : Species)
		{
			const float Before = S.Fitness;
			float Drift = Stream.FRandRange(-Scale, Scale);
			if (LeaderFitness > 1.3f && S.Name == LeaderName && Drift > 0.0f)
			{
				Drift *= 0.45f;
			}
			if (Before < 0.7f)
			{
				Drift = FMath::Max(Drift, -0.01f) + 0.015f;
			}
			if (bWinter && S.Traits.Contains(TEXT("wytrzymałość")))
			{
				Drift = FMath::Max(Drift, -0.05f);
			}
			S.Fitness = FMath::Clamp(Before + Drift, 0.3f, 2.0f);
			if (S.Fitness > 1.15f && Stream.FRand() < 0.35f)
			{
				const FString Trait = TraitPool[Stream.RandRange(0, TraitPool.Num() - 1)];
				if (!S.Traits.Contains(Trait))
				{
					S.Traits.Add(Trait);
				}
			}
		}

		if (ProjectedGeneration % 3 == 0 && Species.Num() < 8)
		{
			const FString Name = NewSpeciesPool[Stream.RandRange(0, NewSpeciesPool.Num() - 1)];
			bool bExists = false;
			for (const FNeonSpeciesState& S : Species)
			{
				bExists |= S.Name == Name;
			}
			if (!bExists)
			{
				FNeonSpeciesState NewSpecies;
				NewSpecies.Name = Name;
				NewSpecies.Fitness = 1.02f;
				NewSpecies.Traits.Add(TEXT("nowa nisza"));
				Species.Add(NewSpecies);
			}
		}

		int32 RegionChangeTotal = 0;
		for (FNeonRegionState& R : Regions)
		{
			auto ChangeField = [&Stream, &RegionChangeTotal](int32& Field)
			{
				const int32 Before = Field;
				Field = FMath::Clamp(Before + Stream.RandRange(-1, 1), 0, 10);
				RegionChangeTotal += FMath::Abs(Field - Before);
			};
			ChangeField(R.NeonLevel);
			ChangeField(R.MagicLevel);
			ChangeField(R.Danger);
			ChangeField(R.Vegetation);
		}
		ShiftSeismicLocal(Regions, Stream);

		// Wydarzenie projekcji używa osobnego strumienia daty, jak rdzeń NEON-a.
		FRandomStream EventStream(StepDate.GetYear() * 372 + StepDate.GetMonth() * 31 + StepDate.GetDay());
		FString EventTitle;
		ELastNeonRegion EventRegion = Regions.IsEmpty() ? ELastNeonRegion::BielskoBiala : Regions[0].Region;
		TArray<FNeonRegionState> SeismicRegions;
		int32 MaxSeismic = 0;
		for (const FNeonRegionState& R : Regions)
		{
			if (R.SeismicActivity > 0)
			{
				SeismicRegions.Add(R);
				MaxSeismic = FMath::Max(MaxSeismic, R.SeismicActivity);
			}
		}
		if (!SeismicRegions.IsEmpty() && EventStream.FRand() < 0.06f + MaxSeismic * 0.02f)
		{
			const FNeonRegionState& Quake = SeismicRegions[EventStream.RandRange(0, SeismicRegions.Num() - 1)];
			EventTitle = TEXT("Wstrząs sejsmiczny");
			EventRegion = Quake.Region;
			for (FNeonRegionState& R : Regions)
			{
				if (R.Region == EventRegion)
				{
					R.MagicLevel = FMath::Clamp(R.MagicLevel + 1, 0, 10);
					R.Vegetation = FMath::Clamp(R.Vegetation - 1, 0, 10);
					R.Danger = FMath::Clamp(R.Danger + 1, 0, 10);
				}
			}
		}
		else
		{
			EventTitle = EventPool[EventStream.RandRange(0, EventPool.Num() - 1)];
			if (!Regions.IsEmpty())
			{
				EventRegion = Regions[EventStream.RandRange(0, Regions.Num() - 1)].Region;
			}
		}

		const FQBRAINLocalMetrics Metrics = CalculateLocalMetrics(Species, Regions, RegionChangeTotal);
		FQBRAINProjectionPoint Point;
		Point.Time.Generation = ProjectedGeneration;
		Point.Time.Timestamp = StepDate;
		Point.Time.OffsetGenerations = Step;
		Point.Time.bProjection = true;
		Point.MeanFitness = Metrics.MeanFitness;
		Point.MinFitness = Metrics.MinFitness;
		Point.LeaderGap = Metrics.LeaderGap;
		Point.AverageDanger = Metrics.AverageDanger;
		Point.SeismicHomeRisk = Metrics.SeismicHomeRisk;
		Point.Instability = Metrics.Instability;
		Point.Risk = Metrics.Risk;
		Point.Utility = Metrics.Utility;
		Point.Uncertainty = FMath::Clamp(0.08f + FMath::Sqrt(static_cast<float>(Step)) * 0.055f + Scale * 0.8f, 0.0f, 0.85f);
		Point.EventTitle = EventTitle;
		Point.EventRegion = EventRegion;
		Result.Points.Add(Point);

		DiscountedUtility += Metrics.Utility / (1.0f + 0.08f * Step);
		MaxRisk = FMath::Max(MaxRisk, Metrics.Risk);
		MinFitness = FMath::Min(MinFitness, Metrics.MinFitness);
		UncertaintySum += Point.Uncertainty;
		bCritical |= Metrics.CriticalSpeciesCount > 0;
	}

	Result.MaxRisk = MaxRisk;
	Result.TerminalRisk = Result.Points.IsEmpty() ? 0.0f : Result.Points.Last().Risk;
	Result.MinFitness = MinFitness == FLT_MAX ? 1.0f : MinFitness;
	Result.AverageUncertainty = Result.Points.IsEmpty() ? 0.0f : UncertaintySum / Result.Points.Num();
	Result.DecisionScore = DiscountedUtility - 3.0f * Result.MaxRisk - 1.5f * Result.TerminalRisk - 0.5f * Result.AverageUncertainty;
	Result.bRejected = Result.MinFitness < 0.45f || Result.MaxRisk > 0.78f || bCritical;
	Result.FinalSpecies = Species;
	Result.FinalRegions = Regions;
	if (Result.bRejected)
	{
		Result.Risks.Add(TEXT("wariant odrzucony przez Q-BRAIN: trajektoria przekracza próg bezpieczeństwa"));
	}
	for (const FNeonSpeciesState& S : Species)
	{
		if (S.Fitness < 0.7f)
		{
			Result.Risks.Add(FString::Printf(TEXT("słaby gatunek w projekcji: %s (%.2f)"), *S.Name, S.Fitness));
		}
	}
	if (MaxRisk > 0.55f)
	{
		Result.Risks.Add(FString::Printf(TEXT("maksymalne ryzyko trajektorii wynosi %.2f"), MaxRisk));
	}
	if (Result.Risks.IsEmpty())
	{
		Result.Risks.Add(TEXT("brak krytycznych ryzyk w horyzoncie projekcji; pozostaje niepewność modelu"));
	}
	return Result;
}

FQBRAINForecast UQBRAINSubsystem::BuildForecastFromProjection(
	const TArray<FQBRAINVariantProjection>& Projections,
	EQBRAINVariant Recommended,
	const FString& Reason,
	int32 HorizonGenerations,
	int32 HorizonDays,
	bool bFromCore) const
{
	FQBRAINForecast Forecast;
	UNeonWorldSubsystem* Neon = GetNeon();
	if (!Neon || Projections.IsEmpty())
	{
		return Forecast;
	}
	const FQBRAINVariantProjection* Variant = nullptr;
	for (const FQBRAINVariantProjection& P : Projections)
	{
		if (P.Variant == Recommended)
		{
			Variant = &P;
			break;
		}
	}
	if (!Variant)
	{
		return Forecast;
	}

	Forecast.bAvailable = true;
	Forecast.bFromCore = bFromCore;
	Forecast.CurrentGeneration = Neon->WorldGeneration;
	Forecast.HorizonGenerations = HorizonGenerations;
	Forecast.HorizonDays = HorizonDays;
	Forecast.RecommendedVariant = Recommended;
	Forecast.DecisionReason = Reason;
	Forecast.AverageUncertainty = Variant->AverageUncertainty;

	auto FindRegion = [](const TArray<FNeonRegionState>& Regions, ELastNeonRegion Region) -> const FNeonRegionState*
	{
		for (const FNeonRegionState& R : Regions)
		{
			if (R.Region == Region)
			{
				return &R;
			}
		}
		return nullptr;
	};

	for (const FNeonRegionState& Current : Neon->Regions)
	{
		FQBRAINRegionForecast RF;
		RF.Region = Current.Region;
		RF.Current = Current;
		if (const FNeonRegionState* Projected = FindRegion(Variant->FinalRegions, Current.Region))
		{
			RF.Projected = *Projected;
		}
		else
		{
			RF.Projected = Current;
		}
		const float Horizon = FMath::Max(1, HorizonGenerations);
		RF.NeonTrendPerGeneration = (RF.Projected.NeonLevel - Current.NeonLevel) / Horizon;
		RF.MagicTrendPerGeneration = (RF.Projected.MagicLevel - Current.MagicLevel) / Horizon;
		RF.DangerTrendPerGeneration = (RF.Projected.Danger - Current.Danger) / Horizon;
		RF.VegetationTrendPerGeneration = (RF.Projected.Vegetation - Current.Vegetation) / Horizon;
		RF.SeismicTrendPerGeneration = (RF.Projected.SeismicActivity - Current.SeismicActivity) / Horizon;
		RF.bSeismicRegion = Current.SeismicActivity > 0;
		RF.bAlwaysSafe = Current.Region == ELastNeonRegion::BielskoBiala || Current.Region == ELastNeonRegion::Wroclaw;

		float Survival = 1.0f;
		float StrongSurvival = 1.0f;
		float MagnitudeSum = 0.0f;
		int32 MagnitudeCount = 0;
		for (int32 Step = 1; Step <= HorizonGenerations; ++Step)
		{
			const float Alpha = Step / Horizon;
			const float Activity = FMath::Lerp(
				static_cast<float>(Current.SeismicActivity),
				static_cast<float>(RF.Projected.SeismicActivity), Alpha);
			const float Danger = FMath::Lerp(
				static_cast<float>(Current.Danger),
				static_cast<float>(RF.Projected.Danger), Alpha);
			const float Probability = Activity <= 0.0f ? 0.0f
				: FMath::Clamp(0.06f + Activity * 0.025f + Danger * 0.005f, 0.0f, 0.65f);
			Survival *= 1.0f - Probability;
			StrongSurvival *= 1.0f - (Activity >= 5.0f ? Probability * 0.25f : 0.0f);
			if (Activity > 0.0f)
			{
				MagnitudeSum += 2.0f + Activity * 0.6f + 0.75f;
				MagnitudeCount++;
			}
		}
		RF.ProbabilityAnyQuake = 1.0f - Survival;
		RF.ProbabilityStrongQuake = 1.0f - StrongSurvival;
		RF.ExpectedMagnitude = MagnitudeCount > 0 ? MagnitudeSum / MagnitudeCount : 0.0f;
		RF.RiskLevel = !RF.bSeismicRegion ? TEXT("bezpieczny")
			: (RF.ProbabilityAnyQuake >= 0.75f ? TEXT("wysokie")
			: (RF.ProbabilityAnyQuake >= 0.45f ? TEXT("podwyższone")
			: (RF.ProbabilityAnyQuake >= 0.2f ? TEXT("umiarkowane") : TEXT("niskie"))));
		Forecast.Regions.Add(RF);
	}

	// Pogoda: te same bazowe prawdopodobieństwa co UWeatherSubsystem,
	// korygowane projekcją neon/magia/roślinność.
	const FDateTime Now = FDateTime::Now();
	const int32 Month = Now.GetMonth();
	FQBRAINWeatherForecast Weather;
	Weather.bAvailable = true;
	if (Neon->TodaysEvent.Title == TEXT("Burza neonowa"))
	{
		Weather.ClearProbability = 0.0f;
		Weather.RainProbability = 0.0f;
		Weather.SnowProbability = 0.0f;
		Weather.NeonStormProbability = 1.0f;
	}
	else if (Month == 12 || Month == 1 || Month == 2)
	{
		Weather.ClearProbability = 0.40f;
		Weather.RainProbability = 0.15f;
		Weather.SnowProbability = 0.40f;
		Weather.NeonStormProbability = 0.05f;
	}
	else if (Month >= 6 && Month <= 8)
	{
		Weather.ClearProbability = 0.55f;
		Weather.RainProbability = 0.30f;
		Weather.SnowProbability = 0.0f;
		Weather.NeonStormProbability = 0.15f;
	}
	else
	{
		Weather.ClearProbability = 0.50f;
		Weather.RainProbability = 0.30f;
		Weather.SnowProbability = 0.05f;
		Weather.NeonStormProbability = 0.15f;
	}
	float AvgNeon = 0.0f;
	float AvgMagic = 0.0f;
	float AvgVegetation = 0.0f;
	for (const FNeonRegionState& R : Variant->FinalRegions)
	{
		AvgNeon += R.NeonLevel;
		AvgMagic += R.MagicLevel;
		AvgVegetation += R.Vegetation;
	}
	const float Count = FMath::Max(1, Variant->FinalRegions.Num());
	AvgNeon /= Count;
	AvgMagic /= Count;
	AvgVegetation /= Count;
	Weather.NeonStormProbability += FMath::Max(0.0f, (AvgMagic - 2.0f) * 0.02f + (AvgNeon - 2.0f) * 0.01f);
	Weather.RainProbability += FMath::Max(0.0f, (AvgVegetation - 2.0f) * 0.008f);
	const float Total = Weather.ClearProbability + Weather.RainProbability
		+ Weather.SnowProbability + Weather.NeonStormProbability;
	if (Total > 0.0f)
	{
		Weather.ClearProbability /= Total;
		Weather.RainProbability /= Total;
		Weather.SnowProbability /= Total;
		Weather.NeonStormProbability /= Total;
	}
	Weather.DominantWeather = TEXT("Clear");
	float BestProbability = Weather.ClearProbability;
	if (Weather.RainProbability > BestProbability) { Weather.DominantWeather = TEXT("Rain"); BestProbability = Weather.RainProbability; }
	if (Weather.SnowProbability > BestProbability) { Weather.DominantWeather = TEXT("Snow"); BestProbability = Weather.SnowProbability; }
	if (Weather.NeonStormProbability > BestProbability) { Weather.DominantWeather = TEXT("NeonStorm"); }
	Forecast.Weather = Weather;

	// Temperatury regionów: klimat Polski + stan regionu (jak UWeatherSubsystem).
	static const float MonthBase[12] = { -2.0f, 0.0f, 4.0f, 9.0f, 14.0f, 17.0f, 19.0f, 19.0f, 14.0f, 9.0f, 4.0f, 0.0f };
	auto TemperatureFor = [&Weather, Month](const FNeonRegionState& R)
	{
		float T = MonthBase[FMath::Clamp(Month - 1, 0, 11)];
		switch (R.Region)
		{
		case ELastNeonRegion::BielskoBiala: T -= 1.5f; break;
		case ELastNeonRegion::Rzeszow: T -= 1.0f; break;
		case ELastNeonRegion::Kielce: T -= 0.5f; break;
		case ELastNeonRegion::Bialystok: T -= 1.5f; break;
		case ELastNeonRegion::Olsztyn: T -= 1.0f; break;
		case ELastNeonRegion::Lublin: T -= 0.5f; break;
		case ELastNeonRegion::Wroclaw: T += 1.0f; break;
		case ELastNeonRegion::ZielonaGora: T += 1.0f; break;
		case ELastNeonRegion::Szczecin: T += 0.5f; break;
		case ELastNeonRegion::Poznan: T += 0.5f; break;
		case ELastNeonRegion::Warszawa: T += 0.5f; break;
		case ELastNeonRegion::Gdansk: T += 0.5f; break;
		case ELastNeonRegion::Katowice: T += 0.5f; break;
		default: break;
		}
		T += R.NeonLevel * 0.3f - R.Vegetation * 0.2f;
		T += Weather.SnowProbability * -2.0f + Weather.RainProbability * -1.0f + Weather.NeonStormProbability * 1.0f;
		return T;
	};
	for (FQBRAINRegionForecast& RF : Forecast.Regions)
	{
		RF.TemperatureCurrentC = TemperatureFor(RF.Current);
		RF.TemperatureProjectedC = TemperatureFor(RF.Projected);
	}

	// Migracje: powinowactwo cech gatunku do regionów (wniosek modelu).
	auto Affinity = [](const FNeonSpeciesState& S, const FNeonRegionState& R)
	{
		float Score = S.Fitness * 0.15f;
		if (S.Traits.Contains(TEXT("wrażliwość na magię")) || S.Traits.Contains(TEXT("magia"))) Score += R.MagicLevel * 0.55f;
		if (S.Traits.Contains(TEXT("świetlista aura"))) Score += R.MagicLevel * 0.3f + R.NeonLevel * 0.25f;
		if (S.Traits.Contains(TEXT("kamuflaż neonowy")) || S.Traits.Contains(TEXT("świecące oczy"))) Score += R.NeonLevel * 0.45f;
		if (S.Traits.Contains(TEXT("cichy krok"))) Score += R.Vegetation * 0.4f;
		if (S.Traits.Contains(TEXT("wytrzymałość"))) Score += R.Danger * 0.3f + R.Vegetation * 0.1f;
		if (S.Traits.Contains(TEXT("odporność na mróz")))
		{
			Score += (R.Region == ELastNeonRegion::Bialystok || R.Region == ELastNeonRegion::Olsztyn
				|| R.Region == ELastNeonRegion::BielskoBiala || R.Region == ELastNeonRegion::Rzeszow
				|| R.Region == ELastNeonRegion::Gdansk) ? 1.2f : 0.1f;
		}
		if (S.Traits.Contains(TEXT("lot")) || S.Traits.Contains(TEXT("inteligencja"))) Score += R.MagicLevel * 0.3f + R.NeonLevel * 0.2f;
		if (S.Traits.Contains(TEXT("szybkość")) || S.Traits.Contains(TEXT("nocny łowca"))) Score += R.Danger * 0.2f + (10 - R.Vegetation) * 0.12f;
		if (S.Traits.Contains(TEXT("powolność"))) Score += R.Vegetation * 0.35f - R.Danger * 0.1f;
		if (S.Traits.Contains(TEXT("ulotność"))) Score += R.MagicLevel * 0.25f + R.Vegetation * 0.2f;
		return Score;
	};
	for (const FNeonSpeciesState& S : Neon->Species)
	{
		const FNeonRegionState* CurrentBest = nullptr;
		float CurrentScore = -FLT_MAX;
		for (const FNeonRegionState& R : Neon->Regions)
		{
			const float Score = Affinity(S, R);
			if (Score > CurrentScore)
			{
				CurrentScore = Score;
				CurrentBest = &R;
			}
		}
		const FNeonSpeciesState* ProjectedSpecies = &S;
		for (const FNeonSpeciesState& Candidate : Variant->FinalSpecies)
		{
			if (Candidate.Name == S.Name)
			{
				ProjectedSpecies = &Candidate;
				break;
			}
		}
		const FNeonRegionState* ProjectedBest = nullptr;
		float ProjectedScore = -FLT_MAX;
		for (const FNeonRegionState& R : Variant->FinalRegions)
		{
			const float Score = Affinity(*ProjectedSpecies, R);
			if (Score > ProjectedScore)
			{
				ProjectedScore = Score;
				ProjectedBest = &R;
			}
		}
		if (CurrentBest && ProjectedBest)
		{
			FQBRAINSpeciesMigrationForecast Migration;
			Migration.Species = S.Name;
			Migration.InferredCurrentRegion = CurrentBest->Region;
			Migration.ProjectedRegion = ProjectedBest->Region;
			Migration.FitnessBefore = S.Fitness;
			Migration.FitnessProjected = ProjectedSpecies->Fitness;
			float Likelihood = FMath::Clamp(
				FMath::Abs(ProjectedScore - CurrentScore) / 6.0f
				+ FMath::Abs(ProjectedSpecies->Fitness - S.Fitness), 0.0f, 0.85f);
			if (ProjectedBest->Region != CurrentBest->Region)
			{
				Likelihood = FMath::Clamp(Likelihood + 0.18f, 0.0f, 0.85f);
			}
			Migration.MovementLikelihood = Likelihood;
			Forecast.SpeciesMigrations.Add(Migration);
		}
	}
	return Forecast;
}

FQBRAINDeedSimulation UQBRAINSubsystem::SimulateDeedLocal(
	const FString& PlayerName,
	ELastNeonDeed Deed,
	ELastNeonRegion Region,
	float CurrentMorality,
	int32 Generations) const
{
	FQBRAINDeedSimulation Result;
	Result.bAvailable = true;
	Result.bFromCore = false;
	Result.Player = PlayerName;
	Result.Deed = Deed;
	Result.Region = Region;
	Result.DeedWeight = UFateComponent::GetDeedWeight(Deed);
	Result.MoralityBefore = CurrentMorality;
	Result.MoralityAfter = FMath::Clamp(CurrentMorality + Result.DeedWeight, -100.0f, 100.0f);
	auto PathFor = [](float Morality)
	{
		return Morality >= 30.0f ? EFatePath::Pure : (Morality <= -30.0f ? EFatePath::Guilty : EFatePath::Neutral);
	};
	Result.FatePathBefore = PathFor(Result.MoralityBefore);
	Result.FatePathAfter = PathFor(Result.MoralityAfter);
	Result.bPathChanged = Result.FatePathBefore != Result.FatePathAfter;
	Result.MarketPriceMultiplierAfter = FMath::Clamp(1.0f - Result.MoralityAfter * 0.0025f, 0.8f, 1.35f);
	Result.CreatureAggressionMultiplierAfter = FMath::Clamp(1.0f - Result.MoralityAfter * 0.004f, 0.6f, 1.5f);
	Result.FateQuestId = Result.FatePathAfter == EFatePath::Pure ? TEXT("Fate_Pure_Guardian")
		: (Result.FatePathAfter == EFatePath::Guilty ? TEXT("Fate_Guilty_Redemption") : TEXT("Fate_Neutral_Path"));

	UNeonWorldSubsystem* Neon = GetNeon();
	if (Neon)
	{
		const FDateTime Now = FDateTime::Now();
		const int32 BaseSeed = Now.GetYear() * 10000 + Now.GetMonth() * 100 + Now.GetDay()
			+ (Neon->WorldGeneration + 1) * 7919;
		TArray<FQBRAINVariantProjection> Baseline;
		TArray<FNeonRegionState> DeedRegions = Neon->Regions;
		for (FNeonRegionState& R : DeedRegions)
		{
			if (R.Region != Region)
			{
				continue;
			}
			if (Deed == ELastNeonDeed::DestroyedProperty || Deed == ELastNeonDeed::HarmedSurvivor
				|| Deed == ELastNeonDeed::StoleResource || Deed == ELastNeonDeed::LootedRuins)
			{
				R.Danger = FMath::Clamp(R.Danger + 1, 0, 10);
			}
			if (Deed == ELastNeonDeed::DestroyedProperty)
			{
				R.Vegetation = FMath::Clamp(R.Vegetation - 1, 0, 10);
				R.NeonLevel = FMath::Clamp(R.NeonLevel - 1, 0, 10);
			}
			if (Deed == ELastNeonDeed::HelpedSurvivor || Deed == ELastNeonDeed::SavedLife
				|| Deed == ELastNeonDeed::RescuedFromRubble || Deed == ELastNeonDeed::CompletedQuest)
			{
				R.Danger = FMath::Clamp(R.Danger - 1, 0, 10);
			}
			if (Deed == ELastNeonDeed::OfferedToNeon)
			{
				R.MagicLevel = FMath::Clamp(R.MagicLevel + 1, 0, 10);
			}
			if (Deed == ELastNeonDeed::DefiledNeonCore)
			{
				R.MagicLevel = FMath::Clamp(R.MagicLevel + 1, 0, 10);
				R.NeonLevel = FMath::Clamp(R.NeonLevel + 1, 0, 10);
				R.Danger = FMath::Clamp(R.Danger + 2, 0, 10);
			}
			if (Deed == ELastNeonDeed::LootedRuins)
			{
				R.MagicLevel = FMath::Clamp(R.MagicLevel + 1, 0, 10);
			}
		}
		TArray<FQBRAINVariantProjection> WithDeed;
		for (int32 Index = 0; Index < 3; ++Index)
		{
			Baseline.Add(SimulateVariantLocal(VariantFromIndex(Index), Neon->Species, Neon->Regions, Generations, Neon->WorldGeneration, BaseSeed));
			WithDeed.Add(SimulateVariantLocal(VariantFromIndex(Index), Neon->Species, DeedRegions, Generations, Neon->WorldGeneration, BaseSeed));
		}
		EQBRAINVariant BaselineVariant = EQBRAINVariant::Balanced;
		EQBRAINVariant DeedVariant = EQBRAINVariant::Balanced;
		bool bForced = false;
		const FQBRAINVariantProjection* BaselineBest = FindRecommendedProjection(Baseline, BaselineVariant, bForced);
		const FQBRAINVariantProjection* DeedBest = FindRecommendedProjection(WithDeed, DeedVariant, bForced);
		if (BaselineBest && DeedBest)
		{
			Result.RiskDelta = DeedBest->MaxRisk - BaselineBest->MaxRisk;
			Result.DecisionScoreDelta = DeedBest->DecisionScore - BaselineBest->DecisionScore;
		}
	}

	if (Deed == ELastNeonDeed::DefiledNeonCore
		|| (Result.FatePathAfter == EFatePath::Guilty && Result.FatePathBefore != EFatePath::Guilty))
	{
		Result.NeonRecommendation = TEXT("intervene_with_redemption");
		Result.NeonRecommendationText = TEXT("NEON powinien zareagować zadaniem odkupienia i ostrzeżeniem.");
	}
	else if (Result.DeedWeight < 0.0f && (Result.RiskDelta > 0.08f || Result.MoralityAfter <= -30.0f))
	{
		Result.NeonRecommendation = TEXT("warn_player");
		Result.NeonRecommendationText = TEXT("NEON powinien ostrzec gracza: projekcja pokazuje wzrost ryzyka losu.");
	}
	else if (Result.DeedWeight > 0.0f)
	{
		Result.NeonRecommendation = TEXT("reinforce");
		Result.NeonRecommendationText = TEXT("NEON powinien wzmocnić czyn komunikatem i zadaniem zgodnym ze ścieżką losu.");
	}
	else
	{
		Result.NeonRecommendation = TEXT("observe");
		Result.NeonRecommendationText = TEXT("NEON powinien obserwować dalsze wybory gracza.");
	}
	return Result;
}

float UQBRAINSubsystem::GetSeismicQuakeProbability(ELastNeonRegion Region) const
{
	for (const FQBRAINRegionForecast& RF : LastForecast.Regions)
	{
		if (RF.Region == Region)
		{
			return RF.ProbabilityAnyQuake;
		}
	}
	if (UNeonWorldSubsystem* Neon = GetNeon())
	{
		const int32 Activity = Neon->GetSeismicActivity(Region);
		if (Activity <= 0)
		{
			return 0.0f;
		}
		const float P = FMath::Clamp(0.06f + Activity * 0.025f + Neon->GetRegionState(Region).Danger * 0.005f, 0.0f, 0.65f);
		return 1.0f - FMath::Pow(1.0f - P, static_cast<float>(FMath::Max(1, LastForecast.HorizonGenerations)));
	}
	return 0.0f;
}

float UQBRAINSubsystem::GetSeismicScheduleMultiplier(ELastNeonRegion Region) const
{
	UNeonWorldSubsystem* Neon = GetNeon();
	if (!Neon || Neon->GetSeismicActivity(Region) <= 0)
	{
		return 0.0f;
	}
	if (!LastForecast.bAvailable)
	{
		return 1.0f;
	}
	const float Probability = GetSeismicQuakeProbability(Region);
	// Prognoza moduluje harmonogram w bezpiecznym zakresie; reguły stref,
	// rzadkości silnych wstrząsów i cooldown pozostają w SeismicSubsystem.
	return FMath::Clamp(0.65f + Probability * 0.9f, 0.65f, 1.55f);
}

void UQBRAINSubsystem::RefreshLocalAdminTimeline()
{
	TArray<FQBRAINAdminTimelinePoint> Preserved;
	for (const FQBRAINAdminTimelinePoint& P : AdminTimelinePoints)
	{
		if (!P.Time.bProjection)
		{
			Preserved.Add(P);
		}
	}
	AdminTimelinePoints = Preserved;

	if (UNeonWorldSubsystem* Neon = GetNeon())
	{
		bool bHasCurrent = false;
		for (const FQBRAINAdminTimelinePoint& P : AdminTimelinePoints)
		{
			bHasCurrent |= P.Time.Generation == Neon->WorldGeneration && P.Kind == TEXT("snapshot");
		}
		if (!bHasCurrent)
		{
			FQBRAINAdminTimelinePoint Current;
			Current.Time.Generation = Neon->WorldGeneration;
			Current.Time.Timestamp = FDateTime::Now();
			Current.Kind = TEXT("snapshot");
			Current.Label = FString::Printf(TEXT("Pokolenie %d — bieżące t"), Neon->WorldGeneration);
			Current.Detail = FString::Printf(TEXT("Wydarzenie: %s (%s)"), *Neon->TodaysEvent.Title, *GetLastNeonRegionDisplayName(Neon->TodaysEvent.Region));
			Current.bCompleteSnapshot = true;
			AdminTimelinePoints.Add(Current);
		}
	}

	for (const FQBRAINVariantProjection& P : LastProjections)
	{
		if (P.Variant != RecommendedVariant)
		{
			continue;
		}
		for (const FQBRAINProjectionPoint& Point : P.Points)
		{
			FQBRAINAdminTimelinePoint TimelinePoint;
			TimelinePoint.Time = Point.Time;
			TimelinePoint.Kind = TEXT("projection");
			TimelinePoint.Label = FString::Printf(TEXT("Pokolenie %d — projekcja %s"), Point.Time.Generation, *VariantDisplayName(P.Variant));
			TimelinePoint.Detail = FString::Printf(TEXT("Wydarzenie: %s; ryzyko %.2f; niepewność %.2f"), *Point.EventTitle, Point.Risk, Point.Uncertainty);
			TimelinePoint.Risk = Point.Risk;
			TimelinePoint.Uncertainty = Point.Uncertainty;
			AdminTimelinePoints.Add(TimelinePoint);
		}
	}
	AdminTimelinePoints.Sort([](const FQBRAINAdminTimelinePoint& A, const FQBRAINAdminTimelinePoint& B)
	{
		if (A.Time.Generation != B.Time.Generation)
		{
			return A.Time.Generation < B.Time.Generation;
		}
		return A.Time.bProjection < B.Time.bProjection;
	});
	OnAdminTimelineUpdated.Broadcast();
}

FString UQBRAINSubsystem::GetAdminTimelineText() const
{
	FString Text = TEXT("Q-BRAIN 4D — oś czasu świata (przestrzeń 3D + zmienna czasu t)\n");
	if (!LastDecisionReason.IsEmpty())
	{
		Text += LastDecisionReason + TEXT("\n");
	}
	for (const FQBRAINAdminTimelinePoint& P : AdminTimelinePoints)
	{
		Text += FString::Printf(TEXT("%s %s — %s\n"),
			P.Time.bProjection ? TEXT("◇") : TEXT("●"),
			*P.Label,
			*P.Detail);
	}
	Text += TEXT("Czas jest zmienną obliczeniową modelu, nie dowodem dodatkowego wymiaru przestrzennego.");
	return Text;
}

bool UQBRAINSubsystem::ParseProjectionJson(const FString& Json, TArray<FQBRAINVariantProjection>& OutProjections, EQBRAINVariant& OutRecommended, FString& OutReason) const
{
	TSharedPtr<FJsonObject> Root;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return false;
	}
	Root->TryGetStringField(TEXT("decision_reason"), OutReason);
	const TArray<TSharedPtr<FJsonValue>>* Variants = nullptr;
	if (!Root->TryGetArrayField(TEXT("variants"), Variants))
	{
		return false;
	}
	OutProjections.Reset();
	for (const TSharedPtr<FJsonValue>& Value : *Variants)
	{
		const TSharedPtr<FJsonObject>* Object = nullptr;
		if (!Value->TryGetObject(Object))
		{
			continue;
		}
		FQBRAINVariantProjection Projection;
		double Index = 1.0;
		(*Object)->TryGetNumberField(TEXT("index"), Index);
		Projection.Variant = VariantFromIndex(static_cast<int32>(Index));
		(*Object)->TryGetNumberField(TEXT("decision_score"), Projection.DecisionScore);
		(*Object)->TryGetNumberField(TEXT("max_risk"), Projection.MaxRisk);
		(*Object)->TryGetNumberField(TEXT("terminal_risk"), Projection.TerminalRisk);
		(*Object)->TryGetNumberField(TEXT("min_fitness"), Projection.MinFitness);
		(*Object)->TryGetNumberField(TEXT("avg_uncertainty"), Projection.AverageUncertainty);
		(*Object)->TryGetBoolField(TEXT("rejected"), Projection.bRejected);
		const TArray<TSharedPtr<FJsonValue>>* Risks = nullptr;
		if ((*Object)->TryGetArrayField(TEXT("risks"), Risks))
		{
			for (const TSharedPtr<FJsonValue>& Risk : *Risks)
			{
				Projection.Risks.Add(Risk->AsString());
			}
		}
		const TArray<TSharedPtr<FJsonValue>>* Points = nullptr;
		if ((*Object)->TryGetArrayField(TEXT("points"), Points))
		{
			for (const TSharedPtr<FJsonValue>& PointValue : *Points)
			{
				const TSharedPtr<FJsonObject>* PointObject = nullptr;
				if (!PointValue->TryGetObject(PointObject))
				{
					continue;
				}
				FQBRAINProjectionPoint Point;
				double Generation = 0.0;
				(*PointObject)->TryGetNumberField(TEXT("generation"), Generation);
				Point.Time.Generation = static_cast<int32>(Generation);
				double Offset = 0.0;
				(*PointObject)->TryGetNumberField(TEXT("t_offset"), Offset);
				Point.Time.OffsetGenerations = static_cast<int32>(Offset);
				Point.Time.bProjection = true;
				FString DateText;
				if ((*PointObject)->TryGetStringField(TEXT("date"), DateText))
				{
					Point.Time.Timestamp = ParseDateTime(DateText);
				}
				(*PointObject)->TryGetNumberField(TEXT("uncertainty"), Point.Uncertainty);
				const TSharedPtr<FJsonObject>* Metrics = nullptr;
				if ((*PointObject)->TryGetObjectField(TEXT("metrics"), Metrics))
				{
					(*Metrics)->TryGetNumberField(TEXT("mean_fitness"), Point.MeanFitness);
					(*Metrics)->TryGetNumberField(TEXT("min_fitness"), Point.MinFitness);
					(*Metrics)->TryGetNumberField(TEXT("leader_gap"), Point.LeaderGap);
					(*Metrics)->TryGetNumberField(TEXT("avg_danger"), Point.AverageDanger);
					(*Metrics)->TryGetNumberField(TEXT("seismic_home_risk"), Point.SeismicHomeRisk);
					(*Metrics)->TryGetNumberField(TEXT("instability"), Point.Instability);
					(*Metrics)->TryGetNumberField(TEXT("risk"), Point.Risk);
					(*Metrics)->TryGetNumberField(TEXT("utility"), Point.Utility);
				}
				const TSharedPtr<FJsonObject>* Event = nullptr;
				if ((*PointObject)->TryGetObjectField(TEXT("event"), Event))
				{
					(*Event)->TryGetStringField(TEXT("title"), Point.EventTitle);
					FString RegionName;
					if ((*Event)->TryGetStringField(TEXT("region"), RegionName))
					{
						Point.EventRegion = RegionFromName(RegionName);
					}
				}
				Projection.Points.Add(Point);
			}
		}
		const TArray<TSharedPtr<FJsonValue>>* FinalSpecies = nullptr;
		if ((*Object)->TryGetArrayField(TEXT("final_species"), FinalSpecies))
		{
			for (const TSharedPtr<FJsonValue>& SpeciesValue : *FinalSpecies)
			{
				const TSharedPtr<FJsonObject>* SpeciesObject = nullptr;
				if (SpeciesValue->TryGetObject(SpeciesObject))
				{
					Projection.FinalSpecies.Add(ParseSpeciesState(*SpeciesObject));
				}
			}
		}
		const TArray<TSharedPtr<FJsonValue>>* FinalRegions = nullptr;
		if ((*Object)->TryGetArrayField(TEXT("final_regions"), FinalRegions))
		{
			for (const TSharedPtr<FJsonValue>& RegionValue : *FinalRegions)
			{
				const TSharedPtr<FJsonObject>* RegionObject = nullptr;
				if (RegionValue->TryGetObject(RegionObject))
				{
					Projection.FinalRegions.Add(ParseRegionState(*RegionObject));
				}
			}
		}
		OutProjections.Add(Projection);
	}
	const TSharedPtr<FJsonObject>* Recommended = nullptr;
	if (Root->TryGetObjectField(TEXT("recommended_variant"), Recommended))
	{
		double Index = 1.0;
		(*Recommended)->TryGetNumberField(TEXT("index"), Index);
		OutRecommended = VariantFromIndex(static_cast<int32>(Index));
	}
	return !OutProjections.IsEmpty();
}

bool UQBRAINSubsystem::ParseForecastJson(const FString& Json, FQBRAINForecast& OutForecast) const
{
	TSharedPtr<FJsonObject> Root;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return false;
	}
	OutForecast = FQBRAINForecast();
	OutForecast.bAvailable = true;
	OutForecast.bFromCore = true;
	const TSharedPtr<FJsonObject>* CurrentT = nullptr;
	if (Root->TryGetObjectField(TEXT("current_t"), CurrentT))
	{
		double Generation = 0.0;
		(*CurrentT)->TryGetNumberField(TEXT("generation"), Generation);
		OutForecast.CurrentGeneration = static_cast<int32>(Generation);
	}
	double Number = 0.0;
	if (Root->TryGetNumberField(TEXT("horizon_generations"), Number)) OutForecast.HorizonGenerations = static_cast<int32>(Number);
	if (Root->TryGetNumberField(TEXT("horizon_days"), Number)) OutForecast.HorizonDays = static_cast<int32>(Number);
	const TSharedPtr<FJsonObject>* Recommended = nullptr;
	if (Root->TryGetObjectField(TEXT("recommended_variant"), Recommended))
	{
		double Index = 1.0;
		(*Recommended)->TryGetNumberField(TEXT("index"), Index);
		OutForecast.RecommendedVariant = VariantFromIndex(static_cast<int32>(Index));
	}
	const TSharedPtr<FJsonObject>* Summary = nullptr;
	if (Root->TryGetObjectField(TEXT("projection_summary"), Summary))
	{
		(*Summary)->TryGetStringField(TEXT("decision_reason"), OutForecast.DecisionReason);
	}

	TMap<ELastNeonRegion, TPair<float, float>> Temperatures;
	const TSharedPtr<FJsonObject>* Weather = nullptr;
	if (Root->TryGetObjectField(TEXT("weather"), Weather))
	{
		OutForecast.Weather.bAvailable = true;
		(*Weather)->TryGetStringField(TEXT("dominant_weather"), OutForecast.Weather.DominantWeather);
		const TSharedPtr<FJsonObject>* Probabilities = nullptr;
		if ((*Weather)->TryGetObjectField(TEXT("probabilities"), Probabilities))
		{
			(*Probabilities)->TryGetNumberField(TEXT("Clear"), OutForecast.Weather.ClearProbability);
			(*Probabilities)->TryGetNumberField(TEXT("Rain"), OutForecast.Weather.RainProbability);
			(*Probabilities)->TryGetNumberField(TEXT("Snow"), OutForecast.Weather.SnowProbability);
			(*Probabilities)->TryGetNumberField(TEXT("NeonStorm"), OutForecast.Weather.NeonStormProbability);
		}
		const TArray<TSharedPtr<FJsonValue>>* Trends = nullptr;
		if ((*Weather)->TryGetArrayField(TEXT("temperature_trends"), Trends))
		{
			for (const TSharedPtr<FJsonValue>& Value : *Trends)
			{
				const TSharedPtr<FJsonObject>* Object = nullptr;
				if (!Value->TryGetObject(Object)) continue;
				FString RegionName;
				(*Object)->TryGetStringField(TEXT("region"), RegionName);
				float Current = 0.0f;
				float Projected = 0.0f;
				(*Object)->TryGetNumberField(TEXT("temperature_current_c"), Current);
				(*Object)->TryGetNumberField(TEXT("temperature_projected_c"), Projected);
				Temperatures.Add(RegionFromName(RegionName), TPair<float, float>(Current, Projected));
			}
		}
	}

	const TArray<TSharedPtr<FJsonValue>>* Regions = nullptr;
	if (Root->TryGetArrayField(TEXT("regions"), Regions))
	{
		for (const TSharedPtr<FJsonValue>& Value : *Regions)
		{
			const TSharedPtr<FJsonObject>* Object = nullptr;
			if (!Value->TryGetObject(Object)) continue;
			FQBRAINRegionForecast RF;
			FString RegionName;
			(*Object)->TryGetStringField(TEXT("region"), RegionName);
			RF.Region = RegionFromName(RegionName);
			const TSharedPtr<FJsonObject>* Current = nullptr;
			const TSharedPtr<FJsonObject>* Projected = nullptr;
			if ((*Object)->TryGetObjectField(TEXT("current"), Current))
			{
				RF.Current = ParseRegionState(*Current);
				RF.Current.Region = RF.Region;
			}
			if ((*Object)->TryGetObjectField(TEXT("projected"), Projected))
			{
				RF.Projected = ParseRegionState(*Projected);
				RF.Projected.Region = RF.Region;
			}
			const TSharedPtr<FJsonObject>* Trends = nullptr;
			if ((*Object)->TryGetObjectField(TEXT("trends"), Trends))
			{
				auto TrendValue = [Trends](const TCHAR* Field)
				{
					const TSharedPtr<FJsonObject>* Trend = nullptr;
					float Result = 0.0f;
					if ((*Trends)->TryGetObjectField(Field, Trend))
					{
						(*Trend)->TryGetNumberField(TEXT("per_generation"), Result);
					}
					return Result;
				};
				RF.NeonTrendPerGeneration = TrendValue(TEXT("neon_level"));
				RF.MagicTrendPerGeneration = TrendValue(TEXT("magic_level"));
				RF.DangerTrendPerGeneration = TrendValue(TEXT("danger"));
				RF.VegetationTrendPerGeneration = TrendValue(TEXT("vegetation"));
				RF.SeismicTrendPerGeneration = TrendValue(TEXT("seismic_activity"));
			}
			const TSharedPtr<FJsonObject>* Seismic = nullptr;
			if ((*Object)->TryGetObjectField(TEXT("seismic"), Seismic))
			{
				(*Seismic)->TryGetBoolField(TEXT("is_seismic_region"), RF.bSeismicRegion);
				(*Seismic)->TryGetBoolField(TEXT("always_safe"), RF.bAlwaysSafe);
				(*Seismic)->TryGetNumberField(TEXT("probability_any_quake"), RF.ProbabilityAnyQuake);
				(*Seismic)->TryGetNumberField(TEXT("probability_strong_quake"), RF.ProbabilityStrongQuake);
				(*Seismic)->TryGetNumberField(TEXT("expected_magnitude"), RF.ExpectedMagnitude);
				(*Seismic)->TryGetStringField(TEXT("risk_level"), RF.RiskLevel);
			}
			if (const TPair<float, float>* Temp = Temperatures.Find(RF.Region))
			{
				RF.TemperatureCurrentC = Temp->Key;
				RF.TemperatureProjectedC = Temp->Value;
			}
			OutForecast.Regions.Add(RF);
		}
	}

	const TArray<TSharedPtr<FJsonValue>>* Migrations = nullptr;
	if (Root->TryGetArrayField(TEXT("species_migrations"), Migrations))
	{
		for (const TSharedPtr<FJsonValue>& Value : *Migrations)
		{
			const TSharedPtr<FJsonObject>* Object = nullptr;
			if (!Value->TryGetObject(Object)) continue;
			FQBRAINSpeciesMigrationForecast Migration;
			(*Object)->TryGetStringField(TEXT("species"), Migration.Species);
			FString RegionName;
			if ((*Object)->TryGetStringField(TEXT("model_inferred_current_region"), RegionName))
			{
				Migration.InferredCurrentRegion = RegionFromName(RegionName);
			}
			if ((*Object)->TryGetStringField(TEXT("projected_region"), RegionName))
			{
				Migration.ProjectedRegion = RegionFromName(RegionName);
			}
			(*Object)->TryGetNumberField(TEXT("movement_likelihood"), Migration.MovementLikelihood);
			(*Object)->TryGetNumberField(TEXT("fitness_before"), Migration.FitnessBefore);
			(*Object)->TryGetNumberField(TEXT("fitness_projected"), Migration.FitnessProjected);
			OutForecast.SpeciesMigrations.Add(Migration);
		}
	}
	const TSharedPtr<FJsonObject>* Uncertainty = nullptr;
	if (Root->TryGetObjectField(TEXT("uncertainty"), Uncertainty))
	{
		(*Uncertainty)->TryGetNumberField(TEXT("avg_projection_uncertainty"), OutForecast.AverageUncertainty);
	}
	return true;
}

bool UQBRAINSubsystem::ParseDeedSimulationJson(const FString& Json, FQBRAINDeedSimulation& OutSimulation) const
{
	TSharedPtr<FJsonObject> Root;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return false;
	}
	OutSimulation = FQBRAINDeedSimulation();
	OutSimulation.bAvailable = true;
	OutSimulation.bFromCore = true;
	Root->TryGetStringField(TEXT("player"), OutSimulation.Player);
	FString DeedName;
	if (Root->TryGetStringField(TEXT("deed"), DeedName))
	{
		const int64 Value = StaticEnum<ELastNeonDeed>()->GetValueByNameString(DeedName);
		if (Value != INDEX_NONE)
		{
			OutSimulation.Deed = static_cast<ELastNeonDeed>(Value);
		}
	}
	FString RegionName;
	if (Root->TryGetStringField(TEXT("region"), RegionName))
	{
		OutSimulation.Region = RegionFromName(RegionName);
	}
	Root->TryGetNumberField(TEXT("deed_weight"), OutSimulation.DeedWeight);
	Root->TryGetNumberField(TEXT("morality_before"), OutSimulation.MoralityBefore);
	Root->TryGetNumberField(TEXT("morality_after"), OutSimulation.MoralityAfter);
	FString PathName;
	if (Root->TryGetStringField(TEXT("fate_path_before"), PathName)) OutSimulation.FatePathBefore = FatePathFromName(PathName);
	if (Root->TryGetStringField(TEXT("fate_path_after"), PathName)) OutSimulation.FatePathAfter = FatePathFromName(PathName);
	Root->TryGetBoolField(TEXT("path_changed"), OutSimulation.bPathChanged);
	Root->TryGetNumberField(TEXT("market_price_multiplier_after"), OutSimulation.MarketPriceMultiplierAfter);
	Root->TryGetNumberField(TEXT("creature_aggression_multiplier_after"), OutSimulation.CreatureAggressionMultiplierAfter);
	const TSharedPtr<FJsonObject>* Quest = nullptr;
	if (Root->TryGetObjectField(TEXT("fate_quest"), Quest))
	{
		FString QuestId;
		if ((*Quest)->TryGetStringField(TEXT("quest_id"), QuestId))
		{
			OutSimulation.FateQuestId = FName(*QuestId);
		}
	}
	const TSharedPtr<FJsonObject>* Delta = nullptr;
	if (Root->TryGetObjectField(TEXT("delta"), Delta))
	{
		(*Delta)->TryGetNumberField(TEXT("max_risk"), OutSimulation.RiskDelta);
		(*Delta)->TryGetNumberField(TEXT("decision_score"), OutSimulation.DecisionScoreDelta);
	}
	Root->TryGetStringField(TEXT("neon_recommendation"), OutSimulation.NeonRecommendation);
	Root->TryGetStringField(TEXT("neon_recommendation_pl"), OutSimulation.NeonRecommendationText);
	Root->TryGetBoolField(TEXT("simulation_only"), OutSimulation.bSimulationOnly);
	return true;
}

bool UQBRAINSubsystem::ParseTimelineJson(const FString& Json, TArray<FQBRAINAdminTimelinePoint>& OutPoints) const
{
	TSharedPtr<FJsonObject> Root;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return false;
	}
	const TArray<TSharedPtr<FJsonValue>>* Timeline = nullptr;
	if (!Root->TryGetArrayField(TEXT("timeline"), Timeline))
	{
		return false;
	}
	OutPoints.Reset();
	for (const TSharedPtr<FJsonValue>& Value : *Timeline)
	{
		const TSharedPtr<FJsonObject>* Object = nullptr;
		if (!Value->TryGetObject(Object)) continue;
		FQBRAINAdminTimelinePoint Point;
		(*Object)->TryGetStringField(TEXT("kind"), Point.Kind);
		(*Object)->TryGetBoolField(TEXT("complete"), Point.bCompleteSnapshot);
		const TSharedPtr<FJsonObject>* T = nullptr;
		if ((*Object)->TryGetObjectField(TEXT("t"), T))
		{
			double Generation = 0.0;
			(*T)->TryGetNumberField(TEXT("generation"), Generation);
			Point.Time.Generation = static_cast<int32>(Generation);
			FString Timestamp;
			if ((*T)->TryGetStringField(TEXT("timestamp"), Timestamp))
			{
				Point.Time.Timestamp = ParseDateTime(Timestamp);
			}
		}
		FString Event;
		(*Object)->TryGetStringField(TEXT("event"), Event);
		FString Note;
		(*Object)->TryGetStringField(TEXT("note"), Note);
		FString Reason;
		(*Object)->TryGetStringField(TEXT("reason"), Reason);
		Point.Label = FString::Printf(TEXT("Pokolenie %d — %s"), Point.Time.Generation,
			Point.Kind == TEXT("snapshot") ? TEXT("snapshot") : TEXT("historia"));
		Point.Detail = !Event.IsEmpty() ? Event : (!Note.IsEmpty() ? Note : Reason);
		const TSharedPtr<FJsonObject>* Metrics = nullptr;
		if ((*Object)->TryGetObjectField(TEXT("metrics"), Metrics))
		{
			(*Metrics)->TryGetNumberField(TEXT("risk"), Point.Risk);
		}
		OutPoints.Add(Point);
	}
	return true;
}

EQBRAINVariant UQBRAINSubsystem::VariantFromIndex(int32 Index)
{
	switch (Index)
	{
	case 0: return EQBRAINVariant::Gentle;
	case 2: return EQBRAINVariant::Bold;
	case 1:
	default: return EQBRAINVariant::Balanced;
	}
}

int32 UQBRAINSubsystem::IndexFromVariant(EQBRAINVariant Variant)
{
	switch (Variant)
	{
	case EQBRAINVariant::Gentle: return 0;
	case EQBRAINVariant::Bold: return 2;
	case EQBRAINVariant::Balanced:
	default: return 1;
	}
}

float UQBRAINSubsystem::MutationScale(EQBRAINVariant Variant)
{
	switch (Variant)
	{
	case EQBRAINVariant::Gentle: return 0.04f;
	case EQBRAINVariant::Bold: return 0.18f;
	case EQBRAINVariant::Balanced:
	default: return 0.09f;
	}
}

ELastNeonRegion UQBRAINSubsystem::RegionFromName(const FString& Name)
{
	if (Name == TEXT("Krakow")) return ELastNeonRegion::Krakow;
	if (Name == TEXT("Wroclaw")) return ELastNeonRegion::Wroclaw;
	if (Name == TEXT("Warszawa")) return ELastNeonRegion::Warszawa;
	if (Name == TEXT("Gdansk")) return ELastNeonRegion::Gdansk;
	if (Name == TEXT("Poznan")) return ELastNeonRegion::Poznan;
	if (Name == TEXT("Lodz")) return ELastNeonRegion::Lodz;
	if (Name == TEXT("Szczecin")) return ELastNeonRegion::Szczecin;
	if (Name == TEXT("Lublin")) return ELastNeonRegion::Lublin;
	if (Name == TEXT("Katowice")) return ELastNeonRegion::Katowice;
	if (Name == TEXT("Bialystok")) return ELastNeonRegion::Bialystok;
	if (Name == TEXT("Rzeszow")) return ELastNeonRegion::Rzeszow;
	if (Name == TEXT("Torun")) return ELastNeonRegion::Torun;
	if (Name == TEXT("Bydgoszcz")) return ELastNeonRegion::Bydgoszcz;
	if (Name == TEXT("Opole")) return ELastNeonRegion::Opole;
	if (Name == TEXT("Kielce")) return ELastNeonRegion::Kielce;
	if (Name == TEXT("Olsztyn")) return ELastNeonRegion::Olsztyn;
	if (Name == TEXT("GorzowWielkopolski")) return ELastNeonRegion::GorzowWielkopolski;
	if (Name == TEXT("ZielonaGora")) return ELastNeonRegion::ZielonaGora;
	return ELastNeonRegion::BielskoBiala;
}

EFatePath UQBRAINSubsystem::FatePathFromName(const FString& Name)
{
	if (Name == TEXT("Pure")) return EFatePath::Pure;
	if (Name == TEXT("Guilty")) return EFatePath::Guilty;
	return EFatePath::Neutral;
}

FDateTime UQBRAINSubsystem::ParseDateTime(const FString& Text)
{
	FDateTime Result;
	if (FDateTime::ParseIso8601(*Text, Result))
	{
		return Result;
	}
	if (FDateTime::Parse(*Text, Result))
	{
		return Result;
	}
	return FDateTime::Now();
}

FNeonRegionState UQBRAINSubsystem::ParseRegionState(const TSharedPtr<FJsonObject>& Object)
{
	FNeonRegionState Region;
	if (!Object.IsValid())
	{
		return Region;
	}
	FString RegionName;
	if (Object->TryGetStringField(TEXT("region"), RegionName))
	{
		Region.Region = RegionFromName(RegionName);
	}
	double Number = 0.0;
	if (Object->TryGetNumberField(TEXT("neon_level"), Number)) Region.NeonLevel = static_cast<int32>(Number);
	if (Object->TryGetNumberField(TEXT("magic_level"), Number)) Region.MagicLevel = static_cast<int32>(Number);
	if (Object->TryGetNumberField(TEXT("danger"), Number)) Region.Danger = static_cast<int32>(Number);
	if (Object->TryGetNumberField(TEXT("vegetation"), Number)) Region.Vegetation = static_cast<int32>(Number);
	if (Object->TryGetNumberField(TEXT("seismic_activity"), Number)) Region.SeismicActivity = static_cast<int32>(Number);
	return Region;
}

FNeonSpeciesState UQBRAINSubsystem::ParseSpeciesState(const TSharedPtr<FJsonObject>& Object)
{
	FNeonSpeciesState Species;
	if (!Object.IsValid())
	{
		return Species;
	}
	Object->TryGetStringField(TEXT("name"), Species.Name);
	Object->TryGetNumberField(TEXT("fitness"), Species.Fitness);
	const TArray<TSharedPtr<FJsonValue>>* Traits = nullptr;
	if (Object->TryGetArrayField(TEXT("traits"), Traits))
	{
		for (const TSharedPtr<FJsonValue>& Trait : *Traits)
		{
			Species.Traits.Add(Trait->AsString());
		}
	}
	return Species;
}
