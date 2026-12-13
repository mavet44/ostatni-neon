#include "Emergent/EmergentSubsystem.h"
#include "NeonWorldSubsystem.h"
#include "WeatherSubsystem.h"
#include "Seismic/SeismicSubsystem.h"
#include "NPC/ReputationSubsystem.h"
#include "KarmaComponent.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace
{
	/** Nazwa regionu w rdzeniu NEON-a (JSON) dla enuma UE5. */
	FString CoreRegionName(ELastNeonRegion Region)
	{
		switch (Region)
		{
		case ELastNeonRegion::BielskoBiala: return TEXT("Bielsko-Biała");
		case ELastNeonRegion::Krakow: return TEXT("Kraków");
		case ELastNeonRegion::Wroclaw: return TEXT("Wrocław");
		case ELastNeonRegion::Warszawa: return TEXT("Warszawa");
		case ELastNeonRegion::Gdansk: return TEXT("Gdańsk");
		case ELastNeonRegion::Poznan: return TEXT("Poznań");
		case ELastNeonRegion::Lodz: return TEXT("Łódź");
		case ELastNeonRegion::Szczecin: return TEXT("Szczecin");
		case ELastNeonRegion::Lublin: return TEXT("Lublin");
		case ELastNeonRegion::Katowice: return TEXT("Katowice");
		case ELastNeonRegion::Bialystok: return TEXT("Białystok");
		case ELastNeonRegion::Rzeszow: return TEXT("Rzeszów");
		case ELastNeonRegion::Torun: return TEXT("Toruń");
		case ELastNeonRegion::Bydgoszcz: return TEXT("Bydgoszcz");
		case ELastNeonRegion::Opole: return TEXT("Opole");
		case ELastNeonRegion::Kielce: return TEXT("Kielce");
		case ELastNeonRegion::Olsztyn: return TEXT("Olsztyn");
		case ELastNeonRegion::GorzowWielkopolski: return TEXT("Gorzów Wielkopolski");
		case ELastNeonRegion::ZielonaGora: return TEXT("Zielona Góra");
		}
		return TEXT("Bielsko-Biała");
	}

	bool RegionFromCoreName(const FString& Name, ELastNeonRegion& OutRegion)
	{
		// Rdzeń używa nazw ASCII (Krakow, Wroclaw...) i zakresu {region: ...}.
		static const TPair<const TCHAR*, ELastNeonRegion> Map[] = {
			{ TEXT("BielskoBiala"), ELastNeonRegion::BielskoBiala },
			{ TEXT("Bielsko-Biała"), ELastNeonRegion::BielskoBiala },
			{ TEXT("Krakow"), ELastNeonRegion::Krakow },
			{ TEXT("Kraków"), ELastNeonRegion::Krakow },
			{ TEXT("Wroclaw"), ELastNeonRegion::Wroclaw },
			{ TEXT("Wrocław"), ELastNeonRegion::Wroclaw },
			{ TEXT("Warszawa"), ELastNeonRegion::Warszawa },
			{ TEXT("Gdansk"), ELastNeonRegion::Gdansk },
			{ TEXT("Gdańsk"), ELastNeonRegion::Gdansk },
			{ TEXT("Poznan"), ELastNeonRegion::Poznan },
			{ TEXT("Poznań"), ELastNeonRegion::Poznan },
			{ TEXT("Lodz"), ELastNeonRegion::Lodz },
			{ TEXT("Łódź"), ELastNeonRegion::Lodz },
			{ TEXT("Szczecin"), ELastNeonRegion::Szczecin },
			{ TEXT("Lublin"), ELastNeonRegion::Lublin },
			{ TEXT("Katowice"), ELastNeonRegion::Katowice },
			{ TEXT("Bialystok"), ELastNeonRegion::Bialystok },
			{ TEXT("Białystok"), ELastNeonRegion::Bialystok },
			{ TEXT("Rzeszow"), ELastNeonRegion::Rzeszow },
			{ TEXT("Rzeszów"), ELastNeonRegion::Rzeszow },
			{ TEXT("Torun"), ELastNeonRegion::Torun },
			{ TEXT("Toruń"), ELastNeonRegion::Torun },
			{ TEXT("Bydgoszcz"), ELastNeonRegion::Bydgoszcz },
			{ TEXT("Opole"), ELastNeonRegion::Opole },
			{ TEXT("Kielce"), ELastNeonRegion::Kielce },
			{ TEXT("Olsztyn"), ELastNeonRegion::Olsztyn },
			{ TEXT("GorzowWielkopolski"), ELastNeonRegion::GorzowWielkopolski },
			{ TEXT("Gorzów Wielkopolski"), ELastNeonRegion::GorzowWielkopolski },
			{ TEXT("ZielonaGora"), ELastNeonRegion::ZielonaGora },
			{ TEXT("Zielona Góra"), ELastNeonRegion::ZielonaGora },
		};
		for (const TPair<const TCHAR*, ELastNeonRegion>& Pair : Map)
		{
			if (Name == Pair.Key)
			{
				OutRegion = Pair.Value;
				return true;
			}
		}
		return false;
	}

	float SpeciesFitness(const TArray<FNeonSpeciesState>& Species, const FString& NamePart)
	{
		for (const FNeonSpeciesState& S : Species)
		{
			if (S.Name.Contains(NamePart))
			{
				return FMath::Clamp((S.Fitness - 0.5f) / 1.5f, 0.0f, 1.0f);
			}
		}
		return 0.4f;
	}

	/** Reguła emergencji: iloczyn sygnałów + narracja NEON-a. */
	struct FEmergentRule
	{
		const TCHAR* RuleId;
		const TCHAR* NamePL;
		float (*Strength)(const FEmergentSignals&);
		const TCHAR* Narrative;
		bool bGlobal;
	};

	const FEmergentRule Rules[] = {
		{ TEXT("neon_storm_wolf_hunts"), TEXT("Nocne polowania wilków neonowych"),
			[](const FEmergentSignals& S) { return S.Storm * S.WolfFitness * (0.4f + 0.6f * S.Night); },
			TEXT("Burza neonowa pobudza stada — wilki polują nocą śmielej niż zwykle."), false },
		{ TEXT("drought_rumor_migration"), TEXT("Migracje za plotką o bogactwie"),
			[](const FEmergentSignals& S) { return S.Drought * (0.3f + 0.7f * S.Rumor) * (0.3f + 0.7f * S.Wealth); },
			TEXT("Susza i plotka o bogactwie ciągną wędrowców ku regionowi."), false },
		{ TEXT("quake_bad_karma_bounty_wave"), TEXT("Fala łowców nagród po wstrząsie"),
			[](const FEmergentSignals& S) { return S.Seismic * S.BadKarma * (0.4f + 0.6f * S.Bounty); },
			TEXT("Wstrząs i zła karma przyciągają łowców nagród — region robi się nerwowy."), false },
		{ TEXT("firefly_magic_bloom"), TEXT("Zakwit świetlików runicznych"),
			[](const FEmergentSignals& S) { return S.FireflyFitness * S.Magic * (0.4f + 0.6f * S.Rain); },
			TEXT("Świetliki runiczne zakwitają w magii regionu — mana płynie gęściej."), false },
		{ TEXT("golem_quake_guardians"), TEXT("Golemy strażnicy po wstrząsie"),
			[](const FEmergentSignals& S) { return S.Seismic * S.GolemFitness; },
			TEXT("Po wstrząsie golemy wstają jako strażnicy ruin i schronień."), false },
		{ TEXT("raven_rumor_spread"), TEXT("Krucza poczta plotek"),
			[](const FEmergentSignals& S) { return S.RavenFitness * (0.3f + 0.7f * S.Rumor) * (0.4f + 0.6f * S.Night); },
			TEXT("Kruki runiczne niosą plotki dalej i szybciej niż ludzie."), true },
		{ TEXT("good_karma_trade_boom"), TEXT("Rozkwit handlu dobrej karmy"),
			[](const FEmergentSignals& S) { return S.GoodKarma * (0.4f + 0.6f * S.Wealth); },
			TEXT("Dobra karma otwiera rynki — handel kwitnie, ceny łagodnieją."), false },
		{ TEXT("scarcity_conflict"), TEXT("Konflikty o zasoby"),
			[](const FEmergentSignals& S) { return S.Scarcity * S.Danger * (0.5f + 0.5f * S.BadKarma); },
			TEXT("Niedobór zasobów zaostrza konflikty o zapasy."), false },
		{ TEXT("portal_isolation_drift"), TEXT("Dryf izolacji portalowej"),
			[](const FEmergentSignals& S) { return S.PortalIsolation * (0.3f + 0.7f * S.Magic); },
			TEXT("Odcięte portale dryfują — magia regionu gęstnieje w izolacji."), false },
		{ TEXT("rain_regrowth"), TEXT("Odrodzenie po deszczu"),
			[](const FEmergentSignals& S) { return S.Rain * S.Vegetation; },
			TEXT("Deszcz odradza roślinność — świat oddycha wodą."), false },
	};
}

void UEmergentSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (UWorld* World = GetWorld())
	{
		if (USeismicSubsystem* Seismic = World->GetSubsystem<USeismicSubsystem>())
		{
			Seismic->OnEarthquakeStarted.AddDynamic(this, &UEmergentSubsystem::HandleEarthquakeStarted);
		}
		if (UWeatherSubsystem* Weather = World->GetSubsystem<UWeatherSubsystem>())
		{
			Weather->OnWeatherChanged.AddDynamic(this, &UEmergentSubsystem::HandleWeatherChanged);
		}
		World->GetTimerManager().SetTimer(EvaluateTimer, this, &UEmergentSubsystem::EvaluateEmergence,
			EvaluateIntervalSeconds, true, 5.0f);
	}
}

void UEmergentSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(EvaluateTimer);
	}
	Super::Deinitialize();
}

UNeonWorldSubsystem* UEmergentSubsystem::GetNeonWorld() const
{
	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GI = World->GetGameInstance())
		{
			return GI->GetSubsystem<UNeonWorldSubsystem>();
		}
	}
	return nullptr;
}

void UEmergentSubsystem::EvaluateEmergence()
{
	UNeonWorldSubsystem* Neon = GetNeonWorld();
	if (Neon && !Neon->NeonCoreEndpoint.IsEmpty())
	{
		RequestCoreEvaluation();
	}
	else
	{
		EvaluateLocal();
	}
}

FEmergentSignals UEmergentSubsystem::CollectSignals(ELastNeonRegion Region) const
{
	FEmergentSignals S;
	S.Region = Region;

	UNeonWorldSubsystem* Neon = GetNeonWorld();
	const FNeonRegionState State = Neon ? Neon->GetRegionState(Region) : FNeonRegionState();
	S.Magic = FMath::Clamp(State.MagicLevel / 10.0f, 0.0f, 1.0f);
	S.Vegetation = FMath::Clamp(State.Vegetation / 10.0f, 0.0f, 1.0f);
	S.Danger = FMath::Clamp(State.Danger / 10.0f, 0.0f, 1.0f);
	S.Wealth = FMath::Clamp((State.NeonLevel + State.MagicLevel) / 20.0f, 0.0f, 1.0f);
	S.Scarcity = FMath::Clamp(0.6f * (1.0f - S.Vegetation) + 0.4f * S.Danger, 0.0f, 1.0f);
	S.Night = (Neon && Neon->IsNight()) ? 1.0f : 0.0f;

	if (Neon)
	{
		S.WolfFitness = SpeciesFitness(Neon->Species, TEXT("wilk"));
		S.FireflyFitness = SpeciesFitness(Neon->Species, TEXT("świetlik"));
		S.GolemFitness = SpeciesFitness(Neon->Species, TEXT("golem"));
		S.RavenFitness = SpeciesFitness(Neon->Species, TEXT("kruk"));
	}

	// Pogoda jest globalna, najsilniejsza w regionie gracza.
	if (UWorld* World = GetWorld())
	{
		if (UWeatherSubsystem* Weather = World->GetSubsystem<UWeatherSubsystem>())
		{
			const float Locality = (Weather->PlayerRegion == Region) ? 1.0f : 0.5f;
			S.Storm = (Weather->CurrentWeather == ELastNeonWeather::NeonStorm) ? Locality : 0.0f;
			S.Rain = (Weather->CurrentWeather == ELastNeonWeather::Rain)
				? Locality * FMath::Clamp(0.4f + Weather->GetWetness(), 0.0f, 1.0f) : 0.0f;
			S.Drought = (Weather->CurrentWeather == ELastNeonWeather::Clear)
				? Locality * FMath::Clamp(1.0f - Weather->GetWetness(), 0.0f, 1.0f) : 0.0f;
		}
	}

	// Sygnał sejsmiczny: aktywność regionu + świeży wstrząs (zanika ~2 min).
	if (Neon)
	{
		S.Seismic = FMath::Clamp(Neon->GetSeismicActivity(Region) / 10.0f * 0.5f, 0.0f, 1.0f);
	}
	if (const float* Mag = RecentQuakeMagnitude.Find(Region))
	{
		if (const double* When = RecentQuakeTime.Find(Region))
		{
			const double Age = GetWorld() ? GetWorld()->GetTimeSeconds() - *When : 999.0;
			if (Age < 120.0)
			{
				S.Seismic = FMath::Clamp(FMath::Max(S.Seismic, *Mag / 9.0f), 0.0f, 1.0f);
			}
		}
	}
	S.PortalIsolation = (S.Seismic > 0.5f || S.Storm > 0.5f) ? 0.7f : 0.15f;

	// Karma gracza (Marcus) i nagrody/plotki z reputacji.
	if (UWorld* World = GetWorld())
	{
		if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(World, 0))
		{
			if (UKarmaComponent* Karma = Pawn->FindComponentByClass<UKarmaComponent>())
			{
				const float Score = Karma->GetKarmaScore();
				S.BadKarma = FMath::Clamp(-Score / 100.0f, 0.0f, 1.0f);
				S.GoodKarma = FMath::Clamp(Score / 100.0f, 0.0f, 1.0f);
			}
		}
		if (UGameInstance* GI = World->GetGameInstance())
		{
			if (UReputationSubsystem* Rep = GI->GetSubsystem<UReputationSubsystem>())
			{
				S.Bounty = FMath::Clamp(Rep->GetBountyRegions(TEXT("Marcus")).Num() / 3.0f, 0.0f, 1.0f);
				S.Rumor = FMath::Clamp(FMath::Abs(Rep->GetPerceivedMorality(TEXT("Marcus"), Region)) / 100.0f, 0.0f, 1.0f);
			}
		}
	}
	return S;
}

void UEmergentSubsystem::EvaluateLocal()
{
	UNeonWorldSubsystem* Neon = GetNeonWorld();
	if (!Neon)
	{
		return;
	}

	TMap<FString, float> Fresh;
	for (const FNeonRegionState& State : Neon->Regions)
	{
		const FEmergentSignals S = CollectSignals(State.Region);
		for (const FEmergentRule& Rule : Rules)
		{
			const ELastNeonRegion Scope = Rule.bGlobal ? ELastNeonRegion::BielskoBiala : State.Region;
			const float Strength = Rule.Strength(S);
			const FString Key = FString(Rule.RuleId) + TEXT("@") + CoreRegionName(Scope);
			float& Slot = Fresh.FindOrAdd(Key, 0.0f);
			Slot = FMath::Max(Slot, Strength);
		}
	}

	// Istniejące łańcuchy: wzmacniają się lub wygasają; nowe rodzą się z progu.
	TArray<FEmergentChain> Next;
	for (FEmergentChain Chain : ActiveChains)
	{
		const FString Key = Chain.RuleId + TEXT("@") + CoreRegionName(Chain.Region);
		const float Strength = Fresh.Contains(Key) ? Fresh[Key] : 0.0f;
		Chain.Intensity = FMath::Clamp(Chain.Intensity * 0.82f + Strength * 0.45f, 0.0f, 1.0f);
		if (Chain.Intensity >= 0.22f)
		{
			Next.Add(Chain);
		}
		else
		{
			OnChainExpired.Broadcast(Chain);
		}
		Fresh.Remove(Key);
	}
	int32 Born = 0;
	for (const TPair<FString, float>& Pair : Fresh)
	{
		if (Pair.Value < EmergeThreshold || Born >= 8)
		{
			continue;
		}
		FString RuleId, RegionName;
		if (!Pair.Key.Split(TEXT("@"), &RuleId, &RegionName))
		{
			continue;
		}
		for (const FEmergentRule& Rule : Rules)
		{
			if (RuleId == Rule.RuleId)
			{
				FEmergentChain Chain;
				Chain.RuleId = RuleId;
				Chain.NamePL = Rule.NamePL;
				RegionFromCoreName(RegionName, Chain.Region);
				Chain.Intensity = Pair.Value;
				Chain.Narrative = Rule.Narrative;
				Next.Add(Chain);
				OnChainEmerged.Broadcast(Chain);
				AnnounceChain(Chain);
				++Born;
				break;
			}
		}
	}
	ActiveChains = Next;
	OnEmergentUpdated.Broadcast();
}

void UEmergentSubsystem::AnnounceChain(const FEmergentChain& Chain) const
{
	if (UNeonWorldSubsystem* Neon = GetNeonWorld())
	{
		Neon->OnNeonMessage.Broadcast(
			FString::Printf(TEXT("NEON — emergencja: %s"), *Chain.NamePL),
			FString::Printf(TEXT("%s (%s, natężenie %.2f)"), *Chain.Narrative,
				*CoreRegionName(Chain.Region), Chain.Intensity));
	}
}

// --- Zapytania konsumowane przez inne systemy ---

TArray<FEmergentChain> UEmergentSubsystem::GetChainsForRegion(ELastNeonRegion Region) const
{
	TArray<FEmergentChain> Out;
	for (const FEmergentChain& Chain : ActiveChains)
	{
		if (Chain.Region == Region)
		{
			Out.Add(Chain);
		}
	}
	return Out;
}

float UEmergentSubsystem::GetChainIntensity(const FString& RuleId, ELastNeonRegion Region) const
{
	for (const FEmergentChain& Chain : ActiveChains)
	{
		if (Chain.RuleId == RuleId && Chain.Region == Region)
		{
			return Chain.Intensity;
		}
	}
	return 0.0f;
}

float UEmergentSubsystem::GetWolfAggressionMultiplier(ELastNeonRegion Region) const
{
	return 1.0f + 0.8f * GetChainIntensity(TEXT("neon_storm_wolf_hunts"), Region);
}

float UEmergentSubsystem::GetPriceMultiplier(ELastNeonRegion Region) const
{
	float M = 1.0f;
	M += 0.6f * GetChainIntensity(TEXT("drought_rumor_migration"), Region);
	M += 0.8f * GetChainIntensity(TEXT("scarcity_conflict"), Region);
	M += 0.4f * GetChainIntensity(TEXT("quake_bad_karma_bounty_wave"), Region);
	M -= 0.25f * GetChainIntensity(TEXT("good_karma_trade_boom"), Region);
	return FMath::Clamp(M, 0.6f, 2.2f);
}

float UEmergentSubsystem::GetManaRegenBonus(ELastNeonRegion Region) const
{
	return 0.5f * GetChainIntensity(TEXT("firefly_magic_bloom"), Region);
}

float UEmergentSubsystem::GetRumorSpeedMultiplier() const
{
	float Best = 0.0f;
	for (const FEmergentChain& Chain : ActiveChains)
	{
		if (Chain.RuleId == TEXT("raven_rumor_spread"))
		{
			Best = FMath::Max(Best, Chain.Intensity);
		}
	}
	return 1.0f + 1.0f * Best;
}

float UEmergentSubsystem::GetNpcFearMultiplier(ELastNeonRegion Region) const
{
	return 1.0f
		+ 0.6f * GetChainIntensity(TEXT("quake_bad_karma_bounty_wave"), Region)
		+ 0.4f * GetChainIntensity(TEXT("scarcity_conflict"), Region);
}

bool UEmergentSubsystem::AreGolemGuardiansActive(ELastNeonRegion Region) const
{
	return GetChainIntensity(TEXT("golem_quake_guardians"), Region) >= 0.35f;
}

// --- Reakcje na wydarzenia ---

void UEmergentSubsystem::HandleEarthquakeStarted(FSeismicEvent Event)
{
	RecentQuakeMagnitude.Add(Event.Region, Event.Magnitude);
	if (UWorld* World = GetWorld())
	{
		RecentQuakeTime.Add(Event.Region, World->GetTimeSeconds());
	}
	EvaluateEmergence();
}

void UEmergentSubsystem::HandleWeatherChanged(ELastNeonWeather OldWeather, ELastNeonWeather NewWeather)
{
	EvaluateEmergence();
}

// --- Synchronizacja z rdzeniem NEON-a ---

void UEmergentSubsystem::RequestEmergentFromCore()
{
	UNeonWorldSubsystem* Neon = GetNeonWorld();
	if (!Neon || Neon->NeonCoreEndpoint.IsEmpty() || bCoreRequestInFlight)
	{
		return;
	}
	bCoreRequestInFlight = true;
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Neon->NeonCoreEndpoint + TEXT("/emergent"));
	Request->SetVerb(TEXT("GET"));
	Request->OnProcessRequestComplete().BindUObject(this, &UEmergentSubsystem::OnEmergentResponse);
	Request->ProcessRequest();
}

void UEmergentSubsystem::RequestCoreEvaluation()
{
	UNeonWorldSubsystem* Neon = GetNeonWorld();
	if (!Neon || Neon->NeonCoreEndpoint.IsEmpty() || bCoreRequestInFlight)
	{
		return;
	}
	bCoreRequestInFlight = true;
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Neon->NeonCoreEndpoint + TEXT("/emergent/evaluate"));
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetContentAsString(TEXT("{\"apply_effects\":true,\"register\":true}"));
	Request->OnProcessRequestComplete().BindUObject(this, &UEmergentSubsystem::OnEmergentResponse);
	Request->ProcessRequest();
}

void UEmergentSubsystem::OnEmergentResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	bCoreRequestInFlight = false;
	if (!bWasSuccessful || !Response.IsValid() || Response->GetResponseCode() != 200)
	{
		// Rdzeń niedostępny: lokalna symulacja tych samych reguł.
		EvaluateLocal();
		return;
	}

	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		EvaluateLocal();
		return;
	}

	TArray<FEmergentChain> Next;
	const TArray<TSharedPtr<FJsonValue>>* ChainsJson = nullptr;
	if (Root->TryGetArrayField(TEXT("active_chains"), ChainsJson))
	{
		for (const TSharedPtr<FJsonValue>& Value : *ChainsJson)
		{
			const TSharedPtr<FJsonObject> Obj = Value->AsObject();
			if (!Obj.IsValid())
			{
				continue;
			}
			FEmergentChain Chain;
			Obj->TryGetStringField(TEXT("rule_id"), Chain.RuleId);
			Obj->TryGetStringField(TEXT("name_pl"), Chain.NamePL);
			double Intensity = 0.0;
			if (Obj->TryGetNumberField(TEXT("intensity"), Intensity))
			{
				Chain.Intensity = static_cast<float>(Intensity);
			}
			Obj->TryGetStringField(TEXT("narrative"), Chain.Narrative);
			Obj->TryGetStringField(TEXT("decision_id"), Chain.DecisionId);
			Obj->TryGetStringField(TEXT("sci_claim_id"), Chain.SCIClaimId);
			FString Scope;
			if (!Obj->TryGetStringField(TEXT("scope"), Scope))
			{
				// Zakres rdzenia: {"region": "Krakow"} albo {"global": true}.
				const TSharedPtr<FJsonObject>* ScopeObj = nullptr;
				if (Obj->TryGetObjectField(TEXT("scope"), ScopeObj) && ScopeObj && ScopeObj->IsValid())
				{
					(*ScopeObj)->TryGetStringField(TEXT("region"), Scope);
				}
			}
			RegionFromCoreName(Scope, Chain.Region);
			Next.Add(Chain);
		}
	}

	// Nowe łańcuchy (nieobecne wcześniej) ogłasza głos NEON-a.
	for (const FEmergentChain& Chain : Next)
	{
		bool bKnown = false;
		for (const FEmergentChain& Old : ActiveChains)
		{
			if (Old.RuleId == Chain.RuleId && Old.Region == Chain.Region)
			{
				bKnown = true;
				break;
			}
		}
		if (!bKnown)
		{
			OnChainEmerged.Broadcast(Chain);
			AnnounceChain(Chain);
		}
	}
	for (const FEmergentChain& Old : ActiveChains)
	{
		bool bStill = false;
		for (const FEmergentChain& Chain : Next)
		{
			if (Old.RuleId == Chain.RuleId && Old.Region == Chain.Region)
			{
				bStill = true;
				break;
			}
		}
		if (!bStill)
		{
			OnChainExpired.Broadcast(Old);
		}
	}
	ActiveChains = Next;
	OnEmergentUpdated.Broadcast();
}

bool UEmergentSubsystem::TickEmergent(float DeltaTime)
{
	EvaluateEmergence();
	return true;
}
