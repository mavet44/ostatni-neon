#include "NeonWorldSubsystem.h"

#include "KarmaComponent.h"
#include "World/WorldMapSubsystem.h"
#include "Engine/DirectionalLight.h"
#include "Kismet/GameplayStatics.h"
#include "QuestComponent.h"
#include "QBRAIN/QBRAINSubsystem.h"
#include "QPY/SpatialProgramSubsystem.h"
#include "Responsibility/ResponsibilitySubsystem.h"
#include "PlayerAccountSubsystem.h"
#include "FateComponent.h"
#include "World/WorldMapSubsystem.h"
#include "HttpModule.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "TimerManager.h"

void UNeonWorldSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Domyślny rdzeń NEON-a: lokalny serwer (ue5/neon-core-server, port 8777).
	// Gdy serwer nie działa, gra prowadzi lokalną symulację zastępczą.
	if (NeonCoreEndpoint.IsEmpty())
	{
		NeonCoreEndpoint = TEXT("http://127.0.0.1:8777");
	}

	InitializeWorldState();
}

void UNeonWorldSubsystem::InitializeWorldState()
{
	WorldGeneration = 0;

	auto MakeSpecies = [](const TCHAR* Name, float Fitness, const TCHAR* Trait)
	{
		FNeonSpeciesState S;
		S.Name = Name;
		S.Fitness = Fitness;
		S.Traits.Add(Trait);
		return S;
	};
	Species.Add(MakeSpecies(TEXT("Neonowy wilk"), 1.0f, TEXT("nocny łowca")));
	Species.Add(MakeSpecies(TEXT("Rdzawy golem"), 1.0f, TEXT("wytrzymałość")));
	Species.Add(MakeSpecies(TEXT("Świetlik runiczny"), 1.0f, TEXT("świetlista aura")));

	auto MakeRegion = [](ELastNeonRegion Region, int32 Neon, int32 Magic, int32 Danger, int32 Vegetation, int32 Seismic)
	{
		FNeonRegionState R;
		R.Region = Region;
		R.NeonLevel = Neon;
		R.MagicLevel = Magic;
		R.Danger = Danger;
		R.Vegetation = Vegetation;
		R.SeismicActivity = Seismic;
		return R;
	};
	// Etap 4 (NEON, pokolenie 4): cała Polska — 19 regionów wojewódzkich.
	// Trzęsienia ziemi NIE wszędzie — tylko w danych rejonach (strefy
	// sejsmiczne: Kraków 5, Warszawa 7, Gdańsk 3, Katowice 4, Rzeszów 2).
	// Bielsko-Biała (start, Dom NEON-a) i Wrocław są ZAWSZE bezpieczne.
	Regions.Add(MakeRegion(ELastNeonRegion::BielskoBiala, 2, 2, 1, 3, 0));
	Regions.Add(MakeRegion(ELastNeonRegion::Krakow, 3, 2, 3, 1, 5));
	Regions.Add(MakeRegion(ELastNeonRegion::Wroclaw, 2, 1, 2, 0, 0));
	Regions.Add(MakeRegion(ELastNeonRegion::Warszawa, 4, 3, 4, 1, 7));
	Regions.Add(MakeRegion(ELastNeonRegion::Gdansk, 3, 4, 3, 1, 3));
	Regions.Add(MakeRegion(ELastNeonRegion::Poznan, 3, 2, 3, 3, 0));
	Regions.Add(MakeRegion(ELastNeonRegion::Lodz, 4, 2, 4, 0, 0));
	Regions.Add(MakeRegion(ELastNeonRegion::Szczecin, 3, 3, 3, 2, 0));
	Regions.Add(MakeRegion(ELastNeonRegion::Lublin, 2, 3, 2, 3, 0));
	Regions.Add(MakeRegion(ELastNeonRegion::Katowice, 4, 1, 4, 0, 4));
	Regions.Add(MakeRegion(ELastNeonRegion::Bialystok, 1, 3, 2, 5, 0));
	Regions.Add(MakeRegion(ELastNeonRegion::Rzeszow, 2, 2, 2, 3, 2));
	Regions.Add(MakeRegion(ELastNeonRegion::Torun, 2, 3, 2, 2, 0));
	Regions.Add(MakeRegion(ELastNeonRegion::Bydgoszcz, 3, 2, 3, 2, 0));
	Regions.Add(MakeRegion(ELastNeonRegion::Opole, 2, 1, 2, 2, 0));
	Regions.Add(MakeRegion(ELastNeonRegion::Kielce, 2, 3, 3, 3, 0));
	Regions.Add(MakeRegion(ELastNeonRegion::Olsztyn, 2, 4, 2, 4, 0));
	Regions.Add(MakeRegion(ELastNeonRegion::GorzowWielkopolski, 2, 2, 2, 3, 0));
	Regions.Add(MakeRegion(ELastNeonRegion::ZielonaGora, 2, 2, 2, 4, 0));

	LastEvolutionDate = FDateTime::Now().GetDate();
	GenerateDailyEvent();
}

void UNeonWorldSubsystem::StartWorldClock()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(WorldClockTimer, this, &UNeonWorldSubsystem::UpdateSunAndMoon, 1.0f, true);
		UpdateSunAndMoon();
		RequestWorldStateFromCore();
		RequestSCIClaimsFromCore();
		RequestSCIErrorsFromCore();
		if (UQBRAINSubsystem* QBRAIN = GetGameInstance()->GetSubsystem<UQBRAINSubsystem>())
		{
			// Q-BRAIN 4D: oś czasu i prognozy dla decyzji NEON-a oraz HUD admina.
			QBRAIN->RequestTimeline();
			QBRAIN->RequestForecast();
		}
		if (UResponsibilitySubsystem* Responsibility = GetGameInstance()->GetSubsystem<UResponsibilitySubsystem>())
		{
			// Algorithmic Responsibility: księga decyzji, audyt i błędy.
			Responsibility->RequestAll();
		}
	}
}

float UNeonWorldSubsystem::GetWorldHour() const
{
	const FDateTime Now = FDateTime::Now();
	return Now.GetHour() + Now.GetMinute() / 60.0f + Now.GetSecond() / 3600.0f;
}

bool UNeonWorldSubsystem::IsNight() const
{
	const float Hour = GetWorldHour();
	return Hour < 6.0f || Hour >= 20.0f;
}

void UNeonWorldSubsystem::UpdateSunAndMoon()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Czwarty wymiar: słońce i księżyc podążają za prawdziwym zegarem.
	const float Hour = GetWorldHour();
	const float SunPitch = -((Hour - 6.0f) / 12.0f) * 180.0f; // wschód 6:00, zachód 18:00
	const bool bDay = Hour >= 6.0f && Hour < 20.0f;

	if (ADirectionalLight* Sun = Cast<ADirectionalLight>(UGameplayStatics::GetActorOfClass(World, ADirectionalLight::StaticClass())))
	{
		Sun->SetActorRotation(FRotator(bDay ? SunPitch : SunPitch + 180.0f, -35.0f, 0.0f));
		if (ULightComponent* LightComp = Sun->GetLightComponent())
		{
			LightComp->SetIntensity(bDay ? 3.0f : 0.35f);
			LightComp->SetLightColor(bDay ? FColor(255, 244, 214) : FColor(120, 160, 255));
		}
	}

	// Nowy dzień = nowy cykl ewolucji świata.
	const FDateTime Today = FDateTime::Now().GetDate();
	if (Today != LastEvolutionDate)
	{
		LastEvolutionDate = Today;
		RunEvolutionCycle();
	}
}

void UNeonWorldSubsystem::GenerateDailyEvent()
{
	const FDateTime Now = FDateTime::Now();
	FRandomStream Stream(Now.GetYear() * 372 + Now.GetMonth() * 31 + Now.GetDay());

	static const TArray<TPair<FString, FString>> EventPool = {
		{ TEXT("Burza neonowa"), TEXT("Neonowe wyładowania rozświetlają ruiny. Stworzenia są niespokojne.") },
		{ TEXT("Przebudzenie run"), TEXT("Runy pulsują magią. Świetliki krążą nad ruinami.") },
		{ TEXT("Migracja stworzeń"), TEXT("Stada przemieszczają się w stronę cieplejszych ruin i neonowych schronień.") },
		{ TEXT("Anomalia magiczna"), TEXT("Magia gęstnieje w powietrzu. Zaklęcia są silniejsze, ale mniej stabilne.") },
		{ TEXT("Cisza po upadku"), TEXT("Spokojny dzień. Dobry czas na zbieranie i budowę.") }
	};

	// Trzęsienie ziemi jako wydarzenie dnia — tylko w regionie sejsmicznym
	// (szansa rośnie z najwyższą aktywnością sejsmiczną świata).
	const TArray<ELastNeonRegion> SeismicRegions = GetSeismicRegions();
	int32 MaxSeismic = 0;
	for (const ELastNeonRegion SeismicRegion : SeismicRegions)
	{
		MaxSeismic = FMath::Max(MaxSeismic, GetSeismicActivity(SeismicRegion));
	}
	TodaysEvent.bSeismic = false;
	TodaysEvent.Magnitude = 0.0f;
	if (!SeismicRegions.IsEmpty() && Stream.FRand() < 0.06f + MaxSeismic * 0.02f)
	{
		const ELastNeonRegion QuakeRegion = SeismicRegions[Stream.RandRange(0, SeismicRegions.Num() - 1)];
		const float Magnitude = FMath::Clamp(2.0f + GetSeismicActivity(QuakeRegion) * 0.6f + Stream.FRandRange(0.0f, 1.5f), 1.0f, 9.0f);
		TodaysEvent.Title = TEXT("Wstrząs sejsmiczny");
		TodaysEvent.Description = FString::Printf(
			TEXT("Ziemia drży pod ruinami regionu %s. Magnituda %.1f. Stworzenia uciekają, a runiczne szczeliny otwierają się w gruncie."),
			*GetLastNeonRegionDisplayName(QuakeRegion), Magnitude);
		TodaysEvent.Region = QuakeRegion;
		TodaysEvent.bSeismic = true;
		TodaysEvent.Magnitude = Magnitude;
		TodaysEvent.OccurredAt = Now;
		OnWorldEvent.Broadcast(TodaysEvent);
		return;
	}

	const int32 Index = Stream.RandRange(0, EventPool.Num() - 1);
	TodaysEvent.Title = EventPool[Index].Key;
	TodaysEvent.Description = EventPool[Index].Value;
	TodaysEvent.Region = Regions.IsEmpty() ? ELastNeonRegion::BielskoBiala
		: Regions[Stream.RandRange(0, Regions.Num() - 1)].Region;
	TodaysEvent.OccurredAt = Now;
	// Księga odpowiedzialności: wydarzenie dnia jest decyzją NEON-a
	// (wstrząs sejsmiczny rejestruje osobno AnnounceEarthquake).
	RegisterWorldEventDecision();
	OnWorldEvent.Broadcast(TodaysEvent);
}

float UNeonWorldSubsystem::ScoreEvolutionVariant(int32 VariantIndex, const FRandomStream& Stream) const
{
	// Samokrytycyzm NEON-a: ocena wariantów przed decyzją.
	// 0 = łagodny (ryzyko stagnacji), 1 = zrównoważony, 2 = odważny (ryzyko destabilizacji).
	float Score = 0.0f;
	for (const FNeonSpeciesState& S : Species)
	{
		Score += S.Fitness;
		if (S.Fitness < 0.7f && VariantIndex == 2)
		{
			Score -= 2.0f; // odważny wariant grozi wymarciem słabego gatunku
		}
	}
	if (VariantIndex == 0)
	{
		Score -= 1.0f; // stagnacja
	}
	if (VariantIndex == 1)
	{
		Score += 1.5f; // równowaga rozwoju i bezpieczeństwa
	}
	return Score + Stream.FRandRange(0.0f, 0.25f);
}

void UNeonWorldSubsystem::ApplyEvolutionVariant(int32 VariantIndex, FRandomStream& Stream)
{
	const float MutationScale = VariantIndex == 0 ? 0.04f : (VariantIndex == 1 ? 0.09f : 0.18f);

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
	const int32 Month = FDateTime::Now().GetMonth();
	const bool bWinter = Month == 12 || Month == 1 || Month == 2;

	for (FNeonSpeciesState& S : Species)
	{
		const float Before = S.Fitness;
		float Drift = Stream.FRandRange(-MutationScale, MutationScale);
		// Zabezpieczenia Q-BRAIN 4D — identyczne jak w projekcji rdzenia:
		// hamulec lidera, ochrona niszy słabego gatunku i limit kary zimowej.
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
			static const TArray<FString> TraitPool = {
				TEXT("odporność na mróz"), TEXT("cichy krok"), TEXT("kamuflaż neonowy"),
				TEXT("świetlista aura"), TEXT("szybka regeneracja"), TEXT("wrażliwość na magię")
			};
			const FString NewTrait = TraitPool[Stream.RandRange(0, TraitPool.Num() - 1)];
			if (!S.Traits.Contains(NewTrait))
			{
				S.Traits.Add(NewTrait);
			}
		}
	}

	// Nowy gatunek co kilka pokoleń (ochrona niszy: start z fitness 1.02).
	if (WorldGeneration % 3 == 0 && Species.Num() < 8)
	{
		static const TArray<FString> NewSpeciesPool = {
			TEXT("Kruk runiczny"), TEXT("Neonowy jeleń"), TEXT("Rdzawy pająk"), TEXT("Mglisty upiór")
		};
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

	// Regiony zmieniają się ewolucyjnie, nie rewolucyjnie.
	for (FNeonRegionState& R : Regions)
	{
		R.NeonLevel = FMath::Clamp(R.NeonLevel + Stream.RandRange(-1, 1), 0, 10);
		R.MagicLevel = FMath::Clamp(R.MagicLevel + Stream.RandRange(-1, 1), 0, 10);
		R.Danger = FMath::Clamp(R.Danger + Stream.RandRange(-1, 1), 0, 10);
		R.Vegetation = FMath::Clamp(R.Vegetation + Stream.RandRange(-1, 1), 0, 10);
	}

	// NEON przesuwa aktywność sejsmiczną między regionami (tylko część
	// regionów jest sejsmiczna), a silny wstrząs zmienia region: runiczne
	// szczeliny podnoszą magię, roślinność cierpi.
	ShiftSeismicActivity(Stream);
	if (TodaysEvent.bSeismic)
	{
		for (FNeonRegionState& R : Regions)
		{
			if (R.Region == TodaysEvent.Region)
			{
				R.MagicLevel = FMath::Clamp(R.MagicLevel + 1, 0, 10);
				R.Vegetation = FMath::Clamp(R.Vegetation - 1, 0, 10);
				R.Danger = FMath::Clamp(R.Danger + 1, 0, 10);
			}
		}
	}
}

void UNeonWorldSubsystem::ShiftSeismicActivity(FRandomStream& Stream)
{
	// Niezmiennik świata (decyzja admina): trzęsienia tylko w danych
	// rejonach. Zawsze tylko mniejszość regionów jest sejsmiczna
	// (maks. 1/3 regionów, co najmniej 1 strefa), a Bielsko-Biała
	// i Wrocław są zawsze bezpieczne — NEON nigdy nie budzi tam sejsmiki.
	for (FNeonRegionState& R : Regions)
	{
		if (IsAlwaysSeismicSafe(R.Region))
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
			R.SeismicActivity = Stream.RandRange(1, 3); // nowa strefa sejsmiczna rodzi się słabo
		}
	}

	auto CountSeismic = [this]()
	{
		int32 Count = 0;
		for (const FNeonRegionState& R : Regions)
		{
			Count += R.SeismicActivity > 0 ? 1 : 0;
		}
		return Count;
	};

	// Za dużo stref sejsmicznych: wycisz najsłabszą (mniejszość regionów).
	const int32 MaxSeismicRegions = FMath::Max(1, Regions.Num() / 3);
	while (CountSeismic() > MaxSeismicRegions)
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
	// Brak stref: NEON budzi sejsmikę w regionie o najwyższym zagrożeniu
	// (nigdy w regionach zawsze bezpiecznych).
	if (CountSeismic() == 0)
	{
		FNeonRegionState* MostDangerous = nullptr;
		for (FNeonRegionState& R : Regions)
		{
			if (IsAlwaysSeismicSafe(R.Region))
			{
				continue;
			}
			if (!MostDangerous || R.Danger > MostDangerous->Danger)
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

bool UNeonWorldSubsystem::IsPortalOpen(FName PortalName) const
{
	return GetPortalClosedReason(PortalName).IsEmpty();
}

bool UNeonWorldSubsystem::IsPortalOpenForPlayer(FName PortalName, AActor* Player) const
{
	if (!IsPortalOpen(PortalName))
	{
		return false;
	}
	// Karma NEON-a: zła karma zamyka portale przed graczem (powrót karmy).
	if (Player)
	{
		if (const UKarmaComponent* Karma = Player->FindComponentByClass<UKarmaComponent>())
		{
			return !Karma->ArePortalsClosed();
		}
	}
	return true;
}

FString UNeonWorldSubsystem::ResolveCorePlayerName(AActor* Player) const
{
	if (UPlayerAccountSubsystem* Accounts = GetGameInstance()->GetSubsystem<UPlayerAccountSubsystem>())
	{
		if (Accounts->IsLoggedIn())
		{
			return Accounts->GetCurrentAccount().Username;
		}
	}
	return Player ? Player->GetName() : TEXT("unknown");
}

void UNeonWorldSubsystem::OnPlayerKillDeed(AActor* Player, ELastNeonDeed Deed, float MoralityScore, const FKillDeedContext& Context)
{
	// Lokalna reakcja fabularna jak dla zwykłego czynu (zadania losu, QPY, Q-BRAIN).
	OnPlayerDeed(Player, Deed, MoralityScore);
	// Rdzeń dostaje pełny kontekst zabójstwa: karma, kontrakty, plotka.
	SendKillDeedToCore(Player, Deed, MoralityScore, Context);
	// NEON komentuje karmę po czynie zabójstwa.
	RequestKarmaFromCore(ResolveCorePlayerName(Player));
}

void UNeonWorldSubsystem::SendKillDeedToCore(AActor* Player, ELastNeonDeed Deed, float MoralityScore, const FKillDeedContext& Context)
{
	if (NeonCoreEndpoint.IsEmpty())
	{
		return; // tryb offline: lokalna reakcja fabularna już zadziałała
	}
	TSharedPtr<FJsonObject> Payload = MakeShareable(new FJsonObject());
	Payload->SetStringField(TEXT("deed"), StaticEnum<ELastNeonDeed>()->GetNameStringByValue(static_cast<int64>(Deed)));
	Payload->SetNumberField(TEXT("morality"), MoralityScore);
	Payload->SetStringField(TEXT("player"), ResolveCorePlayerName(Player));
	Payload->SetStringField(TEXT("target_id"), Context.TargetId);
	Payload->SetStringField(TEXT("target_kind"), Context.TargetKind);
	Payload->SetBoolField(TEXT("self_defense"), Context.bSelfDefense);
	Payload->SetBoolField(TEXT("silent"), Context.bSilent);
	Payload->SetBoolField(TEXT("captured_alive"), Context.bCapturedAlive);
	Payload->SetStringField(TEXT("method"), Context.Method);
	Payload->SetNumberField(TEXT("witnesses"), Context.Witnesses);
	if (UWorldMapSubsystem* WorldMap = GetGameInstance()->GetSubsystem<UWorldMapSubsystem>())
	{
		Payload->SetStringField(TEXT("region"),
			GetLastNeonRegionTagName(WorldMap->GetCurrentPlayerRegion()).ToString());
	}
	Payload->SetStringField(TEXT("timestamp"), FDateTime::UtcNow().ToIso8601());

	FString Body;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
	FJsonSerializer::Serialize(Payload.ToSharedRef(), Writer);

	LastDeedPlayer = Player;
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(NeonCoreEndpoint + TEXT("/deed"));
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetContentAsString(Body);
	Request->OnProcessRequestComplete().BindUObject(this, &UNeonWorldSubsystem::OnDeedResponse);
	Request->ProcessRequest();
}

void UNeonWorldSubsystem::RequestKarmaFromCore(const FString& PlayerName)
{
	if (NeonCoreEndpoint.IsEmpty() || PlayerName.IsEmpty())
	{
		return;
	}
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(NeonCoreEndpoint + FString::Printf(TEXT("/karma?player=%s"), *PlayerName));
	Request->SetVerb(TEXT("GET"));
	Request->OnProcessRequestComplete().BindUObject(this, &UNeonWorldSubsystem::OnKarmaResponse);
	Request->ProcessRequest();
}

void UNeonWorldSubsystem::OnKarmaResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	if (!bWasSuccessful || !Response.IsValid() || Response->GetResponseCode() != 200)
	{
		return;
	}
	TSharedPtr<FJsonObject> Json;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
	if (!FJsonSerializer::Deserialize(Reader, Json) || !Json.IsValid())
	{
		return;
	}
	if (AActor* Player = LastDeedPlayer.Get())
	{
		ApplyKarmaJson(Player, Json);
	}
}

void UNeonWorldSubsystem::ApplyKarmaJson(AActor* Player, const TSharedPtr<FJsonObject>& KarmaObject)
{
	if (!Player || !KarmaObject.IsValid())
	{
		return;
	}
	UKarmaComponent* Karma = Player->FindComponentByClass<UKarmaComponent>();
	if (!Karma)
	{
		return;
	}
	double Score = 0.0;
	// Dwa kształty rdzenia: karma_view (karma_score) i odpowiedź /deed (karma_after).
	if (!KarmaObject->TryGetNumberField(TEXT("karma_score"), Score))
	{
		KarmaObject->TryGetNumberField(TEXT("karma_after"), Score);
	}
	TArray<FKarmaPendingReturn> Pending;
	const TSharedPtr<FJsonObject>* SinglePending = nullptr;
	if (KarmaObject->TryGetObjectField(TEXT("pending_return"), SinglePending) && SinglePending && (*SinglePending).IsValid())
	{
		FKarmaPendingReturn Return;
		(*SinglePending)->TryGetStringField(TEXT("effect"), Return.Effect);
		(*SinglePending)->TryGetStringField(TEXT("cause"), Return.Cause);
		double Due = 0.0;
		(*SinglePending)->TryGetNumberField(TEXT("due_generation"), Due);
		Return.DueGeneration = static_cast<int32>(Due);
		Pending.Add(Return);
	}
	const TArray<TSharedPtr<FJsonValue>>* PendingArray = nullptr;
	if (KarmaObject->TryGetArrayField(TEXT("pending_returns"), PendingArray))
	{
		for (const TSharedPtr<FJsonValue>& Value : *PendingArray)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (Value->TryGetObject(Obj) && Obj && (*Obj).IsValid())
			{
				FKarmaPendingReturn Return;
				(*Obj)->TryGetStringField(TEXT("effect"), Return.Effect);
				(*Obj)->TryGetStringField(TEXT("cause"), Return.Cause);
				double Due = 0.0;
				(*Obj)->TryGetNumberField(TEXT("due_generation"), Due);
				Return.DueGeneration = static_cast<int32>(Due);
				Pending.Add(Return);
			}
		}
	}
	TArray<FKarmaActiveEffect> Active;
	const TArray<TSharedPtr<FJsonValue>>* ActiveArray = nullptr;
	if (KarmaObject->TryGetArrayField(TEXT("active_effects"), ActiveArray))
	{
		for (const TSharedPtr<FJsonValue>& Value : *ActiveArray)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (Value->TryGetObject(Obj) && Obj && (*Obj).IsValid())
			{
				FKarmaActiveEffect Effect;
				(*Obj)->TryGetStringField(TEXT("effect"), Effect.Effect);
				double Until = 0.0;
				(*Obj)->TryGetNumberField(TEXT("until_generation"), Until);
				Effect.UntilGeneration = static_cast<int32>(Until);
				Active.Add(Effect);
			}
		}
	}
	FString Comment;
	KarmaObject->TryGetStringField(TEXT("neon_comment"), Comment);
	Karma->ApplyKarmaFromCore(static_cast<float>(Score), Pending, Active, Comment);
	if (!Comment.IsEmpty())
	{
		OnNeonMessage.Broadcast(TEXT("NEON — karma"), Comment);
	}
}

FString UNeonWorldSubsystem::GetPortalClosedReason(FName PortalName) const
{
	if (const FString* Reason = ClosedPortals.Find(PortalName))
	{
		return *Reason;
	}

	// NEON zamyka portale przy wydarzeniach świata w regionach trasy:
	// trzęsienie ziemi albo burza neonowa zamyka portal do końca wydarzenia.
	// Trasy portali są znane mapie świata; tu znamy je z nazw POI trasy:
	// Portal_<RegionA>_<RegionB> — sprawdzamy wydarzenie dnia.
	if (TodaysEvent.bSeismic)
	{
		const FString SeismicRegionName = StaticEnum<ELastNeonRegion>()->GetNameStringByValue(
			static_cast<int64>(TodaysEvent.Region));
		if (PortalName.ToString().Contains(SeismicRegionName))
		{
			return FString::Printf(
				TEXT("NEON zamknął portal: wstrząs sejsmiczny w regionie %s. Zostaje droga."),
				*GetLastNeonRegionDisplayName(TodaysEvent.Region));
		}
	}
	if (TodaysEvent.Title == TEXT("Burza neonowa"))
	{
		const FString StormRegionName = StaticEnum<ELastNeonRegion>()->GetNameStringByValue(
			static_cast<int64>(TodaysEvent.Region));
		if (PortalName.ToString().Contains(StormRegionName))
		{
			return FString::Printf(
				TEXT("NEON zamknął portal: burza neonowa nad regionem %s. Zostaje droga."),
				*GetLastNeonRegionDisplayName(TodaysEvent.Region));
		}
	}
	return FString();
}

void UNeonWorldSubsystem::SetPortalClosedByNeon(FName PortalName, bool bClosed, const FString& Reason)
{
	if (bClosed)
	{
		const bool bNewlyClosed = !ClosedPortals.Contains(PortalName);
		ClosedPortals.Add(PortalName, Reason.IsEmpty() ? TEXT("NEON zamknął ten portal.") : Reason);
		if (bNewlyClosed)
		{
			// Księga odpowiedzialności: zamknięcie portalu przez NEON-a.
			RegisterPortalClosureDecision(PortalName, ClosedPortals[PortalName]);
		}
	}
	else
	{
		ClosedPortals.Remove(PortalName);
	}
}

int32 UNeonWorldSubsystem::GetSeismicActivity(ELastNeonRegion Region) const
{
	return GetRegionState(Region).SeismicActivity;
}

TArray<ELastNeonRegion> UNeonWorldSubsystem::GetSeismicRegions() const
{
	TArray<ELastNeonRegion> Result;
	for (const FNeonRegionState& R : Regions)
	{
		if (R.SeismicActivity > 0)
		{
			Result.Add(R.Region);
		}
	}
	return Result;
}

void UNeonWorldSubsystem::AnnounceEarthquake(ELastNeonRegion Region, float Magnitude, bool bAftershock)
{
	FNeonWorldEvent Event;
	Event.Title = bAftershock ? TEXT("Wstrząs wtórny") : TEXT("Wstrząs sejsmiczny");
	Event.Description = FString::Printf(
		TEXT("Ziemia drży pod ruinami regionu %s. Magnituda %.1f. Uciekaj na otwartą przestrzeń — budowle mogą się zawalić."),
		*GetLastNeonRegionDisplayName(Region), Magnitude);
	Event.Region = Region;
	Event.OccurredAt = FDateTime::Now();
	Event.bSeismic = true;
	Event.Magnitude = Magnitude;
	TodaysEvent = Event;
	OnWorldEvent.Broadcast(Event);

	OnNeonMessage.Broadcast(TEXT("NEON — wstrząs sejsmiczny"), Event.Description);
	ReportEarthquakeToCore(Region, Magnitude);

	// Księga odpowiedzialności: wstrząs jest decyzją NEON-a albo
	// komendą admina Marcusa (znacznik z PlayerControllera).
	const bool bAdminCommand = bPendingAdminEarthquake
		&& PendingAdminEarthquakeRegion == Region
		&& (FDateTime::Now() - PendingAdminEarthquakeAt).GetTotalSeconds() < 30.0;
	bPendingAdminEarthquake = false;
	RegisterEarthquakeDecision(Region, Magnitude, bAftershock, bAdminCommand);
}

void UNeonWorldSubsystem::MarkNextEarthquakeAsAdminCommand(ELastNeonRegion Region)
{
	bPendingAdminEarthquake = true;
	PendingAdminEarthquakeRegion = Region;
	PendingAdminEarthquakeAt = FDateTime::Now();
}

void UNeonWorldSubsystem::ClearPendingAdminEarthquake()
{
	bPendingAdminEarthquake = false;
}

void UNeonWorldSubsystem::RegisterPortalClosureDecision(FName PortalName, const FString& Reason)
{
	UResponsibilitySubsystem* Responsibility = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UResponsibilitySubsystem>() : nullptr;
	if (!Responsibility)
	{
		return;
	}
	Responsibility->RegisterSimpleDecision(
		EDecisionType::PortalClosure,
		FString::Printf(TEXT("NEON zamknął portal %s"), *PortalName.ToString()),
		Reason.IsEmpty() ? TEXT("NEON zamknął portal.") : Reason,
		EDecisionSource::NeonAutonomous,
		TEXT("NEON"),
		TEXT("Wydarzenie świata lub decyzja rdzenia NEON-a wymaga zamknięcia portalu do czasu ustąpienia zagrożenia; podróżującym zostaje droga."),
		FString::Printf(TEXT("portal_open:%s"), *PortalName.ToString()),
		-1.0f, 0.0f, 0);
}

void UNeonWorldSubsystem::RegisterFateQuestDecision(AActor* Player, ELastNeonDeed Deed, float MoralityBefore, float MoralityAfter)
{
	UResponsibilitySubsystem* Responsibility = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UResponsibilitySubsystem>() : nullptr;
	if (!Responsibility)
	{
		return;
	}
	FString PlayerName = Player ? Player->GetName() : TEXT("unknown");
	if (UPlayerAccountSubsystem* Accounts = GetGameInstance()->GetSubsystem<UPlayerAccountSubsystem>())
	{
		if (Accounts->IsLoggedIn())
		{
			PlayerName = Accounts->GetCurrentAccount().Username;
		}
	}
	const FLastNeonQuestState Quest = GetFateQuestForPlayer(MoralityAfter);
	const FString DeedName = StaticEnum<ELastNeonDeed>()->GetNameStringByValue(static_cast<int64>(Deed));

	TArray<FDecisionPremise> Premises;
	FDecisionPremise Premise;
	Premise.SciClaim = FString::Printf(
		TEXT("Czyn %s gracza %s zmienił jego moralność z %.0f na %.0f; NEON dostraja fabułę zadaniem losu „%s”."),
		*DeedName, *PlayerName, MoralityBefore, MoralityAfter, *Quest.Title);
	Premise.Confidence = 0.8f;
	Premise.Evidence = TEXT("System losu (FateComponent) i symulacja konsekwencji czynu Q-BRAIN 4D.");
	Premises.Add(Premise);

	TArray<FExpectedEffect> Effects;
	FExpectedEffect MoralityEffect;
	MoralityEffect.Metric = TEXT("morality");
	MoralityEffect.ExpectedDelta = MoralityAfter - MoralityBefore;
	MoralityEffect.ExpectedValue = MoralityAfter;
	MoralityEffect.bHasExpectedValue = true;
	MoralityEffect.Tolerance = 20.0f;
	Effects.Add(MoralityEffect);
	FExpectedEffect StabilityEffect;
	StabilityEffect.Metric = TEXT("avg_danger");
	StabilityEffect.ExpectedDelta = 0.0f;
	StabilityEffect.Tolerance = 2.0f;
	Effects.Add(StabilityEffect);

	Responsibility->RegisterGameDecision(
		EDecisionType::FateQuest,
		FString::Printf(TEXT("NEON przydzielił zadanie losu „%s” graczowi %s"), *Quest.Title, *PlayerName),
		Quest.Objective,
		EDecisionSource::NeonAutonomous,
		TEXT("NEON"),
		Premises, Effects, 1);
}

void UNeonWorldSubsystem::RegisterEarthquakeDecision(ELastNeonRegion Region, float Magnitude, bool bAftershock, bool bAdminCommand)
{
	UResponsibilitySubsystem* Responsibility = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UResponsibilitySubsystem>() : nullptr;
	if (!Responsibility)
	{
		return;
	}
	const FString RegionName = StaticEnum<ELastNeonRegion>()->GetNameStringByValue(static_cast<int64>(Region));
	const int32 Activity = GetSeismicActivity(Region);
	float QuakeProbability = 0.0f;
	if (UQBRAINSubsystem* QBRAIN = GetGameInstance()->GetSubsystem<UQBRAINSubsystem>())
	{
		QuakeProbability = QBRAIN->GetSeismicQuakeProbability(Region);
	}

	TArray<FDecisionPremise> Premises;
	FDecisionPremise Premise;
	if (bAdminCommand)
	{
		Premise.SciClaim = FString::Printf(
			TEXT("Admin Marcus wywołał wstrząs o magnitudzie %.1f w regionie sejsmicznym %s (aktywność %d/10); reguła stref sejsmicznych została zachowana."),
			Magnitude, *GetLastNeonRegionDisplayName(Region), Activity);
		Premise.Confidence = 1.0f;
		Premise.Evidence = TEXT("Komenda admina NeonEarthquake zweryfikowana przez SeismicSubsystem.");
	}
	else
	{
		Premise.SciClaim = FString::Printf(
			TEXT("Region %s ma aktywność sejsmiczną %d/10, a prognoza Q-BRAIN 4D daje prawdopodobieństwo wstrząsu %.2f; NEON dopuszcza wstrząs o magnitudzie %.1f."),
			*GetLastNeonRegionDisplayName(Region), Activity, QuakeProbability, Magnitude);
		Premise.Confidence = FMath::Clamp(0.4f + QuakeProbability * 0.5f, 0.05f, 0.95f);
		Premise.Evidence = TEXT("Harmonogram sejsmiczny NEON-a i prognoza Q-BRAIN 4D.");
	}
	Premises.Add(Premise);

	TArray<FExpectedEffect> Effects;
	auto AddEffect = [&Effects](const FString& Metric, float Delta, float Tolerance)
	{
		FExpectedEffect Effect;
		Effect.Metric = Metric;
		Effect.ExpectedDelta = Delta;
		Effect.Tolerance = Tolerance;
		Effects.Add(Effect);
	};
	AddEffect(FString::Printf(TEXT("danger:%s"), *RegionName), 1.0f, 1.0f);
	AddEffect(FString::Printf(TEXT("vegetation:%s"), *RegionName), -1.0f, 1.0f);
	AddEffect(FString::Printf(TEXT("magic:%s"), *RegionName), 1.0f, 1.0f);

	Responsibility->RegisterGameDecision(
		EDecisionType::Earthquake,
		FString::Printf(TEXT("%s w regionie %s (magnituda %.1f)"),
			bAftershock ? TEXT("Wstrząs wtórny") : TEXT("Trzęsienie ziemi"),
			*GetLastNeonRegionDisplayName(Region), Magnitude),
		FString::Printf(TEXT("NEON zapowiedział wstrząs; szczeliny runiczne i zniszczenia ograniczają się do regionu sejsmicznego %s."),
			*GetLastNeonRegionDisplayName(Region)),
		bAdminCommand ? EDecisionSource::AdminCommand : EDecisionSource::NeonAutonomous,
		bAdminCommand ? TEXT("Marcus") : TEXT("NEON"),
		Premises, Effects, 1);
}

void UNeonWorldSubsystem::RegisterEvolutionDecision(int32 VariantIndex, const FString& QBRAINReason)
{
	UResponsibilitySubsystem* Responsibility = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UResponsibilitySubsystem>() : nullptr;
	if (!Responsibility)
	{
		return;
	}
	const FString VariantName = VariantIndex == 0 ? TEXT("łagodny") : (VariantIndex == 2 ? TEXT("odważny") : TEXT("zrównoważony"));

	TArray<FDecisionPremise> Premises;
	FDecisionPremise Premise;
	Premise.SciClaim = QBRAINReason.IsEmpty()
		? FString::Printf(TEXT("NEON wybrał wariant ewolucji „%s” po samokrytycznej ocenie wariantów."), *VariantName)
		: QBRAINReason;
	Premise.Confidence = 0.7f;
	Premise.Evidence = TEXT("Projekcja trajektorii Q-BRAIN 4D na horyzoncie pokoleń (czas jako zmienna obliczeniowa t).");
	Premises.Add(Premise);

	TArray<FExpectedEffect> Effects;
	bool bFromProjection = false;
	if (UQBRAINSubsystem* QBRAIN = GetGameInstance()->GetSubsystem<UQBRAINSubsystem>())
	{
		for (const FQBRAINVariantProjection& Projection : QBRAIN->LastProjections)
		{
			if (Projection.Variant != QBRAIN->RecommendedVariant || Projection.Points.IsEmpty())
			{
				continue;
			}
			const FQBRAINProjectionPoint& Terminal = Projection.Points.Last();
			auto AddProjected = [&Effects](const FString& Metric, float ExpectedValue, float Tolerance)
			{
				FExpectedEffect Effect;
				Effect.Metric = Metric;
				Effect.ExpectedValue = ExpectedValue;
				Effect.bHasExpectedValue = true;
				Effect.Tolerance = Tolerance;
				Effects.Add(Effect);
			};
			AddProjected(TEXT("mean_fitness"), Terminal.MeanFitness, 0.15f);
			AddProjected(TEXT("min_fitness"), Terminal.MinFitness, 0.15f);
			AddProjected(TEXT("avg_danger"), Terminal.AverageDanger, 1.5f);
			bFromProjection = true;
			break;
		}
	}
	if (!bFromProjection)
	{
		FExpectedEffect Effect;
		Effect.Metric = TEXT("mean_fitness");
		Effect.ExpectedDelta = 0.0f;
		Effect.Tolerance = 0.2f;
		Effects.Add(Effect);
	}

	Responsibility->RegisterGameDecision(
		EDecisionType::Evolution,
		FString::Printf(TEXT("NEON ewoluował świat do pokolenia %d (wariant %s)"), WorldGeneration, *VariantName),
		FString::Printf(TEXT("Cykl ewolucji gatunków i regionów; wydarzenie pokolenia: %s."), *TodaysEvent.Title),
		EDecisionSource::NeonAutonomous,
		TEXT("NEON"),
		Premises, Effects, 5);
}

void UNeonWorldSubsystem::RegisterWorldEventDecision()
{
	UResponsibilitySubsystem* Responsibility = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UResponsibilitySubsystem>() : nullptr;
	if (!Responsibility || TodaysEvent.Title.IsEmpty())
	{
		return;
	}
	Responsibility->RegisterSimpleDecision(
		EDecisionType::WorldEvent,
		FString::Printf(TEXT("Wydarzenie świata: %s"), *TodaysEvent.Title),
		FString::Printf(TEXT("%s (region: %s)"), *TodaysEvent.Description, *GetLastNeonRegionDisplayName(TodaysEvent.Region)),
		EDecisionSource::NeonAutonomous,
		TEXT("NEON"),
		FString::Printf(TEXT("NEON wybrał wydarzenie dnia dla regionu %s na podstawie stanu świata i ziarna daty."),
			*GetLastNeonRegionDisplayName(TodaysEvent.Region)),
		TEXT("avg_danger"), 0.0f, 2.0f, 1);
}

void UNeonWorldSubsystem::ReportEarthquakeToCore(ELastNeonRegion Region, float Magnitude)
{
	if (NeonCoreEndpoint.IsEmpty())
	{
		return; // tryb offline: efekty regionalne stosuje lokalna ewolucja
	}

	TSharedPtr<FJsonObject> Payload = MakeShareable(new FJsonObject());
	Payload->SetStringField(TEXT("region"), StaticEnum<ELastNeonRegion>()->GetNameStringByValue(static_cast<int64>(Region)));
	Payload->SetNumberField(TEXT("magnitude"), Magnitude);
	Payload->SetStringField(TEXT("timestamp"), FDateTime::UtcNow().ToIso8601());

	FString Body;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
	FJsonSerializer::Serialize(Payload.ToSharedRef(), Writer);

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(NeonCoreEndpoint + TEXT("/earthquake"));
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetContentAsString(Body);
	Request->OnProcessRequestComplete().BindUObject(this, &UNeonWorldSubsystem::OnEarthquakeReportResponse);
	Request->ProcessRequest();
}

void UNeonWorldSubsystem::OnEarthquakeReportResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	if (!bWasSuccessful || !Response.IsValid() || Response->GetResponseCode() != 200)
	{
		return; // rdzeń niedostępny — świat działa dalej lokalnie
	}
	// Rdzeń zmienił region po wstrząsie — pobierz świeży stan świata.
	RequestWorldStateFromCore();
}

void UNeonWorldSubsystem::RunEvolutionCycle()
{
	// Rdzeń NEON-a jest źródłem prawdy ewolucji: gra prosi o cykl
	// i pobiera nowy stan świata. Bez rdzenia działa symulacja lokalna.
	if (!NeonCoreEndpoint.IsEmpty())
	{
		TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
		Request->SetURL(NeonCoreEndpoint + TEXT("/evolve"));
		Request->SetVerb(TEXT("POST"));
		Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
		Request->SetContentAsString(TEXT("{}"));
		Request->OnProcessRequestComplete().BindUObject(this, &UNeonWorldSubsystem::OnEvolveResponse);
		Request->ProcessRequest();
		return;
	}
	RunLocalEvolutionCycle();
}

void UNeonWorldSubsystem::OnEvolveResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	if (!bWasSuccessful || !Response.IsValid() || Response->GetResponseCode() != 200)
	{
		// Rdzeń niedostępny — świat ewoluuje lokalnie według tych samych reguł.
		RunLocalEvolutionCycle();
		return;
	}
	RequestWorldStateFromCore();
	// SCI: raport ewolucji z rdzenia zawiera jedno zdanie samokrytyki.
	TSharedPtr<FJsonObject> Json;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
	if (FJsonSerializer::Deserialize(Reader, Json) && Json.IsValid())
	{
		FString Sentence;
		if (Json->TryGetStringField(TEXT("self_criticism_sentence"), Sentence) && !Sentence.IsEmpty())
		{
			LastSelfCriticismSentence = Sentence;
		}
		const TSharedPtr<FJsonObject>* SCIObj = nullptr;
		if (Json->TryGetObjectField(TEXT("sci"), SCIObj) && SCIObj && (*SCIObj).IsValid())
		{
			FString SCISentence;
			if ((*SCIObj)->TryGetStringField(TEXT("self_criticism_sentence"), SCISentence) && !SCISentence.IsEmpty())
			{
				LastSelfCriticismSentence = SCISentence;
			}
		}
		FString NeonMessage;
		Json->TryGetStringField(TEXT("neon_message"), NeonMessage);
		if (NeonMessage.IsEmpty())
		{
			NeonMessage = TEXT("Ewolucja świata zakończona.");
		}
		OnNeonMessage.Broadcast(TEXT("NEON — ewolucja świata"), BuildNeonReportWithSelfCriticism(NeonMessage));
		OnSCIUpdated.Broadcast();
	}
	RequestSCIClaimsFromCore();
	RequestSCIErrorsFromCore();
	// Rdzeń zapisał własny wpis ewolucji w księdze — odśwież widok.
	if (UResponsibilitySubsystem* Responsibility = GetGameInstance()->GetSubsystem<UResponsibilitySubsystem>())
	{
		Responsibility->RequestDecisions();
		Responsibility->RequestAudit();
	}
}

void UNeonWorldSubsystem::RunLocalEvolutionCycle()
{
	const FDateTime Now = FDateTime::Now();
	const int32 BaseSeed = Now.GetYear() * 10000 + Now.GetMonth() * 100 + Now.GetDay()
		+ (WorldGeneration + 1) * 7919;

	// Q-BRAIN 4D: samokrytycyzm oparty o projekcję trajektorii w czasie.
	// Czas jest zmienną obliczeniową t — NEON porównuje warianty na
	// horyzoncie pokoleń i odrzuca te, których przyszłość jest ryzykowna.
	int32 BestVariant = 1;
	FString QBRAINReason;
	TArray<float> VariantScores;
	VariantScores.SetNum(3);
	if (UQBRAINSubsystem* QBRAIN = GetGameInstance()->GetSubsystem<UQBRAINSubsystem>())
	{
		BestVariant = QBRAIN->ChooseEvolutionVariantLocal(5, QBRAINReason);
		for (const FQBRAINVariantProjection& Projection : QBRAIN->LastProjections)
		{
			const int32 VariantIndex = static_cast<int32>(Projection.Variant);
			if (VariantScores.IsValidIndex(VariantIndex))
			{
				VariantScores[VariantIndex] = Projection.DecisionScore;
			}
		}
	}
	else
	{
		FRandomStream ScoreStream(BaseSeed);
		float BestScore = -FLT_MAX;
		for (int32 Variant = 0; Variant < 3; ++Variant)
		{
			const float Score = ScoreEvolutionVariant(Variant, ScoreStream);
			VariantScores[Variant] = Score;
			if (Score > BestScore)
			{
				BestScore = Score;
				BestVariant = Variant;
			}
		}
	}
	// SCI offline: twierdzenia o wariantach przechodzą krytykę przed decyzją.
	RunLocalSCIEvolutionCritique(BestVariant, VariantScores);

	WorldGeneration++;
	FRandomStream Stream(BaseSeed + BestVariant * 100003);
	ApplyEvolutionVariant(BestVariant, Stream);
	GenerateDailyEvent();
	// Księga odpowiedzialności: lokalny cykl ewolucji jest decyzją
	// NEON-a z projekcją Q-BRAIN jako przesłanką (ewaluacja za 5 pokoleń).
	RegisterEvolutionDecision(BestVariant, QBRAINReason);
	if (UQBRAINSubsystem* QBRAIN = GetGameInstance()->GetSubsystem<UQBRAINSubsystem>())
	{
		QBRAIN->RefreshLocalAdminTimeline();
	}

	OnNeonMessage.Broadcast(
		TEXT("NEON — ewolucja świata"),
		BuildNeonReportWithSelfCriticism(FString::Printf(TEXT("Pokolenie %d. Wydarzenie: %s. %s"), WorldGeneration, *TodaysEvent.Title, *QBRAINReason)));
}

void UNeonWorldSubsystem::OnPlayerDeed(AActor* Player, ELastNeonDeed Deed, float MoralityScore)
{
	// Q-BRAIN 4D symuluje konsekwencje czynu w czasie przed reakcją fabularną.
	// MoralityScore przychodzi już po czynie, więc odtwarzamy moralność sprzed czynu.
	if (UQBRAINSubsystem* QBRAIN = GetGameInstance()->GetSubsystem<UQBRAINSubsystem>())
	{
		FString PlayerName = TEXT("unknown");
		if (UPlayerAccountSubsystem* Accounts = GetGameInstance()->GetSubsystem<UPlayerAccountSubsystem>())
		{
			if (Accounts->IsLoggedIn())
			{
				PlayerName = Accounts->GetCurrentAccount().Username;
			}
		}
		ELastNeonRegion DeedRegion = TodaysEvent.Region;
		if (Player && GetWorld())
		{
			if (UWorldMapSubsystem* WorldMap = GetWorld()->GetSubsystem<UWorldMapSubsystem>())
			{
				DeedRegion = WorldMap->GetRegionAtLocation(Player->GetActorLocation());
			}
		}
		const float MoralityBefore = FMath::Clamp(
			MoralityScore - UFateComponent::GetDeedWeight(Deed), -100.0f, 100.0f);
		QBRAIN->SimulateDeed(PlayerName, Deed, DeedRegion, MoralityBefore, 5);
	}

	// QPY SPATIAL: czyn przechodzi przez geometrię losu przy Domu NEON-a
	// w czasie Q-BRAIN; aktywna ścieżka losu oferuje zadanie graczowi.
	if (Player && GetWorld())
	{
		if (USpatialProgramSubsystem* QPY = GetWorld()->GetSubsystem<USpatialProgramSubsystem>())
		{
			QPY->EvaluatePlayerDeed(Player, Deed, MoralityScore);
		}
	}

	SendDeedToCore(Player, Deed, MoralityScore);

	// Księga odpowiedzialności: przydział zadania losu jest decyzją
	// NEON-a — rejestrujemy go, gdy czyn zmienia ścieżkę losu gracza
	// (albo dotyka rdzenia NEON-a, na co NEON zawsze reaguje).
	{
		const float MoralityBefore = FMath::Clamp(
			MoralityScore - UFateComponent::GetDeedWeight(Deed), -100.0f, 100.0f);
		const FName QuestBefore = GetFateQuestForPlayer(MoralityBefore).QuestId;
		const FName QuestAfter = GetFateQuestForPlayer(MoralityScore).QuestId;
		if (QuestBefore != QuestAfter || Deed == ELastNeonDeed::DefiledNeonCore)
		{
			RegisterFateQuestDecision(Player, Deed, MoralityBefore, MoralityScore);
		}
	}

	// Lokalna reakcja fabularna NEON-a (działa też offline).
	if (Deed == ELastNeonDeed::DefiledNeonCore)
	{
		OnNeonMessage.Broadcast(TEXT("NEON"), TEXT("Dotknąłeś mojego rdzenia, śmiertelniku. Twój los właśnie się zmienił."));
	}
	else if (Deed == ELastNeonDeed::OfferedToNeon)
	{
		OnNeonMessage.Broadcast(TEXT("NEON"), TEXT("Przyjmuję twoją ofiarę. Świat pamięta czystych."));
	}
	else if (MoralityScore <= -30.0f)
	{
		OnNeonMessage.Broadcast(TEXT("NEON"), TEXT("Twoje czyny obciążają twój los. Odkupienie jest możliwe — jeśli zechcesz."));
	}
}

FLastNeonQuestState UNeonWorldSubsystem::GetFateQuestForPlayer(float MoralityScore) const
{
	FLastNeonQuestState Quest;
	Quest.bSharedForAllPlayers = false;

	if (MoralityScore >= 30.0f)
	{
		Quest.QuestId = TEXT("Fate_Pure_Guardian");
		Quest.Title = TEXT("Strażnik czystych");
		Quest.Objective = TEXT("NEON powierza ci ochronę ocalałych. Pomóż 3 ocalałym.");
	}
	else if (MoralityScore <= -30.0f)
	{
		Quest.QuestId = TEXT("Fate_Guilty_Redemption");
		Quest.Title = TEXT("Droga odkupienia");
		Quest.Objective = TEXT("NEON daje ci szansę: zwróć to, co zabrałeś, i pomóż ocalałym.");
	}
	else
	{
		Quest.QuestId = TEXT("Fate_Neutral_Path");
		Quest.Title = TEXT("Ścieżka losu");
		Quest.Objective = TEXT("Twoje wybory zdecydują o losie. Pomagaj albo bierz — NEON patrzy.");
	}
	return Quest;
}

TArray<FLastNeonQuestState> UNeonWorldSubsystem::GetSharedQuests() const
{
	auto MakeQuest = [](const TCHAR* Id, const TCHAR* Title, const TCHAR* Objective)
	{
		FLastNeonQuestState Q;
		Q.QuestId = FName(Id);
		Q.Title = Title;
		Q.Objective = Objective;
		Q.bSharedForAllPlayers = true;
		Q.bCompleted = false;
		return Q;
	};

	return {
		MakeQuest(TEXT("Shared_FirstSteps"), TEXT("Pierwsze kroki"), TEXT("Zbierz 5 drewna i zbuduj ognisko.")),
		MakeQuest(TEXT("Shared_NeonHouse"), TEXT("Dom NEON-a"), TEXT("Odwiedź Dom NEON-a koło Bielska-Białej.")),
		MakeQuest(TEXT("Shared_SurviveNight"), TEXT("Przetrwaj noc"), TEXT("Przeżyj pierwszą noc w Meta Universum."))
	};
}

FNeonRegionState UNeonWorldSubsystem::GetRegionState(ELastNeonRegion Region) const
{
	for (const FNeonRegionState& R : Regions)
	{
		if (R.Region == Region)
		{
			return R;
		}
	}
	return FNeonRegionState();
}

FString UNeonWorldSubsystem::BuildNeonReportWithSelfCriticism(const FString& BaseReport) const
{
	const FString Sentence = LastSelfCriticismSentence.IsEmpty()
		? TEXT("Samokrytyka: NEON oznaczy niepewność, zamiast ukrywać ją za pewnością.")
		: LastSelfCriticismSentence;
	if (BaseReport.Contains(Sentence))
	{
		return BaseReport;
	}
	return BaseReport + TEXT(" ") + Sentence;
}

void UNeonWorldSubsystem::SendSCIRequest(const FString& Path, const FString& Verb, const FString& Body,
	void (UNeonWorldSubsystem::*Callback)(FHttpRequestPtr, FHttpResponsePtr, bool))
{
	if (NeonCoreEndpoint.IsEmpty())
	{
		return;
	}
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(NeonCoreEndpoint + Path);
	Request->SetVerb(Verb);
	if (!Body.IsEmpty())
	{
		Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
		Request->SetContentAsString(Body);
	}
	Request->OnProcessRequestComplete().BindUObject(this, Callback);
	Request->ProcessRequest();
}

void UNeonWorldSubsystem::RequestSCIClaimsFromCore()
{
	SendSCIRequest(TEXT("/sci/claims?limit=80"), TEXT("GET"), FString(), &UNeonWorldSubsystem::OnSCIClaimsResponse);
}

void UNeonWorldSubsystem::RequestSCIErrorsFromCore()
{
	SendSCIRequest(TEXT("/sci/errors?limit=80"), TEXT("GET"), FString(), &UNeonWorldSubsystem::OnSCIErrorsResponse);
}

void UNeonWorldSubsystem::SubmitSCIClaim(const FString& ClaimText, bool bRunCycle)
{
	if (ClaimText.TrimStartAndEnd().IsEmpty())
	{
		return;
	}
	if (NeonCoreEndpoint.IsEmpty())
	{
		FNeonSCIClaim Claim;
		Claim.Id = FString::Printf(TEXT("local_sci_%d"), SCIClaims.Num() + 1);
		Claim.Text = ClaimText;
		Claim.Kind = TEXT("generic");
		Claim.Status = ESCIClaimStatus::Criticized;
		Claim.StatusPl = GetSCIStatusDisplayName(Claim.Status);
		Claim.Verdict = ESCIVerdict::Inconclusive;
		Claim.Confidence = 0.3f;
		Claim.Critiques.Add(TEXT("Offline: brak rdzenia NEON-a, więc twierdzenie nie może zostać zweryfikowane dowodami serwera."));
		Claim.VerificationSummary = TEXT("Nierozstrzygnięte offline; wymaga rdzenia NEON-a i dowodów świata.");
		Claim.SelfCriticismSentence = TEXT("Samokrytyka: bez rdzenia NEON-a nie zamienię hipotezy w decyzję.");
		Claim.bDecisionAllowed = false;
		Claim.bAllowedAsHypothesis = true;
		UpsertSCIClaim(Claim);
		LastSelfCriticismSentence = Claim.SelfCriticismSentence;
		OnSCIUpdated.Broadcast();
		return;
	}
	TSharedPtr<FJsonObject> Payload = MakeShareable(new FJsonObject());
	Payload->SetStringField(TEXT("text"), ClaimText);
	Payload->SetStringField(TEXT("source"), TEXT("Marcus admin"));
	Payload->SetBoolField(TEXT("run_cycle"), bRunCycle);
	FString Body;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
	FJsonSerializer::Serialize(Payload.ToSharedRef(), Writer);
	SendSCIRequest(bRunCycle ? TEXT("/sci/cycle") : TEXT("/sci/claim"), TEXT("POST"), Body, &UNeonWorldSubsystem::OnSCICycleResponse);
}

void UNeonWorldSubsystem::RunSCICycleForClaim(const FString& ClaimId)
{
	if (ClaimId.IsEmpty() || NeonCoreEndpoint.IsEmpty())
	{
		return;
	}
	TSharedPtr<FJsonObject> Payload = MakeShareable(new FJsonObject());
	Payload->SetStringField(TEXT("claim_id"), ClaimId);
	FString Body;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
	FJsonSerializer::Serialize(Payload.ToSharedRef(), Writer);
	SendSCIRequest(TEXT("/sci/cycle"), TEXT("POST"), Body, &UNeonWorldSubsystem::OnSCICycleResponse);
}

FNeonSCIClaim UNeonWorldSubsystem::ParseSCIClaimJson(const TSharedPtr<FJsonObject>& Object) const
{
	FNeonSCIClaim Claim;
	if (!Object.IsValid())
	{
		return Claim;
	}
	Object->TryGetStringField(TEXT("id"), Claim.Id);
	Object->TryGetStringField(TEXT("text"), Claim.Text);
	Object->TryGetStringField(TEXT("kind"), Claim.Kind);
	FString StatusName;
	Object->TryGetStringField(TEXT("status"), StatusName);
	Claim.Status = SCIStatusFromName(StatusName);
	Claim.StatusPl = GetSCIStatusDisplayName(Claim.Status);
	double Confidence = 0.5;
	if (Object->TryGetNumberField(TEXT("confidence"), Confidence))
	{
		Claim.Confidence = FMath::Clamp(static_cast<float>(Confidence), 0.0f, 1.0f);
	}
	auto ReadEvidence = [&Object](const TCHAR* Field, TArray<FString>& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Array = nullptr;
		if (!Object->TryGetArrayField(Field, Array))
		{
			return;
		}
		for (const TSharedPtr<FJsonValue>& Value : *Array)
		{
			const TSharedPtr<FJsonObject>* EvidenceObj = nullptr;
			FString Description;
			if (Value->TryGetObject(EvidenceObj) && EvidenceObj && (*EvidenceObj).IsValid()
				&& (*EvidenceObj)->TryGetStringField(TEXT("description"), Description))
			{
				Out.Add(Description);
			}
			else if (Value->TryGetString(Description))
			{
				Out.Add(Description);
			}
		}
	};
	ReadEvidence(TEXT("evidence_for"), Claim.EvidenceFor);
	ReadEvidence(TEXT("evidence_against"), Claim.EvidenceAgainst);
	const TArray<TSharedPtr<FJsonValue>>* CritiquesArray = nullptr;
	if (Object->TryGetArrayField(TEXT("critiques"), CritiquesArray))
	{
		for (const TSharedPtr<FJsonValue>& Value : *CritiquesArray)
		{
			const TSharedPtr<FJsonObject>* CritiqueObj = nullptr;
			FString CritiqueText;
			if (Value->TryGetObject(CritiqueObj) && CritiqueObj && (*CritiqueObj).IsValid()
				&& (*CritiqueObj)->TryGetStringField(TEXT("text"), CritiqueText))
			{
				Claim.Critiques.Add(CritiqueText);
			}
			else if (Value->TryGetString(CritiqueText))
			{
				Claim.Critiques.Add(CritiqueText);
			}
		}
	}
	const TSharedPtr<FJsonObject>* VerificationObj = nullptr;
	if (Object->TryGetObjectField(TEXT("verification"), VerificationObj) && VerificationObj && (*VerificationObj).IsValid())
	{
		FString VerdictName;
		(*VerificationObj)->TryGetStringField(TEXT("verdict"), VerdictName);
		Claim.Verdict = SCIVerdictFromName(VerdictName);
		(*VerificationObj)->TryGetStringField(TEXT("summary"), Claim.VerificationSummary);
	}
	Object->TryGetStringField(TEXT("corrected_claim_id"), Claim.CorrectedClaimId);
	Object->TryGetStringField(TEXT("self_criticism_sentence"), Claim.SelfCriticismSentence);
	const TSharedPtr<FJsonObject>* DecisionObj = nullptr;
	if (Object->TryGetObjectField(TEXT("decision_use"), DecisionObj) && DecisionObj && (*DecisionObj).IsValid())
	{
		(*DecisionObj)->TryGetBoolField(TEXT("allowed"), Claim.bDecisionAllowed);
		(*DecisionObj)->TryGetBoolField(TEXT("allowed_as_hypothesis"), Claim.bAllowedAsHypothesis);
	}
	return Claim;
}

FNeonSCIError UNeonWorldSubsystem::ParseSCIErrorJson(const TSharedPtr<FJsonObject>& Object) const
{
	FNeonSCIError Error;
	if (!Object.IsValid())
	{
		return Error;
	}
	Object->TryGetStringField(TEXT("id"), Error.Id);
	Object->TryGetStringField(TEXT("claim_id"), Error.ClaimId);
	Object->TryGetStringField(TEXT("original_claim"), Error.OriginalClaim);
	Object->TryGetStringField(TEXT("correction"), Error.Correction);
	Object->TryGetStringField(TEXT("corrected_claim_id"), Error.CorrectedClaimId);
	Object->TryGetStringField(TEXT("lesson"), Error.Lesson);
	Object->TryGetStringField(TEXT("severity"), Error.Severity);
	double Generation = 0.0;
	if (Object->TryGetNumberField(TEXT("generation"), Generation))
	{
		Error.Generation = static_cast<int32>(Generation);
	}
	return Error;
}

void UNeonWorldSubsystem::UpsertSCIClaim(const FNeonSCIClaim& Claim)
{
	if (Claim.Id.IsEmpty())
	{
		return;
	}
	for (FNeonSCIClaim& Existing : SCIClaims)
	{
		if (Existing.Id == Claim.Id)
		{
			Existing = Claim;
			return;
		}
	}
	SCIClaims.Add(Claim);
	while (SCIClaims.Num() > 120)
	{
		SCIClaims.RemoveAt(0);
	}
}

void UNeonWorldSubsystem::OnSCIClaimsResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	if (!bWasSuccessful || !Response.IsValid() || Response->GetResponseCode() != 200)
	{
		return;
	}
	TSharedPtr<FJsonObject> Json;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
	if (!FJsonSerializer::Deserialize(Reader, Json) || !Json.IsValid())
	{
		return;
	}
	const TArray<TSharedPtr<FJsonValue>>* ClaimsArray = nullptr;
	if (Json->TryGetArrayField(TEXT("claims"), ClaimsArray))
	{
		SCIClaims.Reset();
		for (const TSharedPtr<FJsonValue>& Value : *ClaimsArray)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (Value->TryGetObject(Obj) && Obj && (*Obj).IsValid())
			{
				SCIClaims.Add(ParseSCIClaimJson(*Obj));
			}
		}
	}
	FString Sentence;
	if (Json->TryGetStringField(TEXT("last_self_criticism"), Sentence) && !Sentence.IsEmpty())
	{
		LastSelfCriticismSentence = Sentence;
	}
	OnSCIUpdated.Broadcast();
}

void UNeonWorldSubsystem::OnSCIErrorsResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	if (!bWasSuccessful || !Response.IsValid() || Response->GetResponseCode() != 200)
	{
		return;
	}
	TSharedPtr<FJsonObject> Json;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
	if (!FJsonSerializer::Deserialize(Reader, Json) || !Json.IsValid())
	{
		return;
	}
	const TArray<TSharedPtr<FJsonValue>>* ErrorsArray = nullptr;
	if (Json->TryGetArrayField(TEXT("errors"), ErrorsArray))
	{
		SCIErrors.Reset();
		for (const TSharedPtr<FJsonValue>& Value : *ErrorsArray)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (Value->TryGetObject(Obj) && Obj && (*Obj).IsValid())
			{
				SCIErrors.Add(ParseSCIErrorJson(*Obj));
			}
		}
	}
	OnSCIUpdated.Broadcast();
}

void UNeonWorldSubsystem::OnSCICycleResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	if (!bWasSuccessful || !Response.IsValid() || Response->GetResponseCode() != 200)
	{
		return;
	}
	TSharedPtr<FJsonObject> Json;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
	if (!FJsonSerializer::Deserialize(Reader, Json) || !Json.IsValid())
	{
		return;
	}
	const TSharedPtr<FJsonObject>* ClaimObj = nullptr;
	if (Json->TryGetObjectField(TEXT("claim"), ClaimObj) && ClaimObj && (*ClaimObj).IsValid())
	{
		UpsertSCIClaim(ParseSCIClaimJson(*ClaimObj));
	}
	const TSharedPtr<FJsonObject>* CorrectedObj = nullptr;
	if (Json->TryGetObjectField(TEXT("corrected_claim"), CorrectedObj) && CorrectedObj && (*CorrectedObj).IsValid())
	{
		UpsertSCIClaim(ParseSCIClaimJson(*CorrectedObj));
	}
	FString Sentence;
	if (Json->TryGetStringField(TEXT("self_criticism_sentence"), Sentence) && !Sentence.IsEmpty())
	{
		LastSelfCriticismSentence = Sentence;
		OnNeonMessage.Broadcast(TEXT("NEON — SCI"), BuildNeonReportWithSelfCriticism(TEXT("Cykl SCI zakończony.")));
	}
	OnSCIUpdated.Broadcast();
	RequestSCIClaimsFromCore();
	RequestSCIErrorsFromCore();
}

void UNeonWorldSubsystem::RunLocalSCIEvolutionCritique(int32 BestVariant, const TArray<float>& VariantScores)
{
	static const TArray<FString> VariantNames = { TEXT("łagodny"), TEXT("zrównoważony"), TEXT("odważny") };
	const FString ChosenId = FString::Printf(TEXT("local_sci_evolution_%d_%d"), WorldGeneration + 1, BestVariant);
	float BestScore = VariantScores.IsValidIndex(BestVariant) ? VariantScores[BestVariant] : 0.0f;
	float RunnerUpScore = -FLT_MAX;
	for (int32 Index = 0; Index < VariantScores.Num(); ++Index)
	{
		if (Index != BestVariant)
		{
			RunnerUpScore = FMath::Max(RunnerUpScore, VariantScores[Index]);
		}
	}
	const float Margin = RunnerUpScore == -FLT_MAX ? 0.0f : BestScore - RunnerUpScore;
	const float ChosenConfidence = FMath::Clamp(0.58f + Margin * 0.04f, 0.5f, 0.8f);

	for (int32 Variant = 0; Variant < 3; ++Variant)
	{
		FNeonSCIClaim Claim;
		Claim.Id = FString::Printf(TEXT("local_sci_evolution_%d_%d"), WorldGeneration + 1, Variant);
		Claim.Text = FString::Printf(TEXT("Wariant %s jest najlepszym wyborem ewolucji pokolenia %d."), *VariantNames[Variant], WorldGeneration + 1);
		Claim.Kind = TEXT("evolution_variant");
		Claim.Critiques.Add(TEXT("Offline: lokalna projekcja nie widzi pełnej trajektorii Q-BRAIN ani danych rdzenia."));
		Claim.EvidenceFor.Add(FString::Printf(TEXT("Lokalny wynik wariantu: %.2f."), VariantScores.IsValidIndex(Variant) ? VariantScores[Variant] : 0.0f));
		if (Variant == BestVariant)
		{
			Claim.Status = ESCIClaimStatus::Verified;
			Claim.Verdict = ESCIVerdict::PartiallySupported;
			Claim.Confidence = ChosenConfidence;
			Claim.VerificationSummary = TEXT("Wariant wybrany po lokalnej krytyce trzech wariantów; pewność ograniczona trybem offline.");
			Claim.SelfCriticismSentence = FString::Printf(
				TEXT("Samokrytyka: wybrałem wariant %s po krytyce trzech wariantów, ale pewność ograniczam do %.2f, bo tryb offline nie widzi pełnej trajektorii Q-BRAIN."),
				*VariantNames[Variant], Claim.Confidence);
			Claim.bDecisionAllowed = true;
			Claim.bAllowedAsHypothesis = false;
			LastSelfCriticismSentence = Claim.SelfCriticismSentence;
		}
		else
		{
			Claim.Status = ESCIClaimStatus::Corrected;
			Claim.Verdict = ESCIVerdict::Refuted;
			Claim.Confidence = 0.18f;
			Claim.VerificationSummary = FString::Printf(TEXT("Lokalna krytyka wskazała wariant %s jako lepszy."), *VariantNames[BestVariant]);
			Claim.CorrectedClaimId = ChosenId;
			Claim.SelfCriticismSentence = FString::Printf(TEXT("Samokrytyka: twierdzenie o optymalności wariantu %s nie przetrwało lokalnej krytyki."), *VariantNames[Variant]);
			Claim.bDecisionAllowed = false;
			Claim.bAllowedAsHypothesis = false;
			FNeonSCIError Error;
			Error.Id = FString::Printf(TEXT("local_sci_error_%d_%d"), WorldGeneration + 1, Variant);
			Error.ClaimId = Claim.Id;
			Error.OriginalClaim = Claim.Text;
			Error.Correction = FString::Printf(TEXT("Wariant %s jest najlepszym lokalnym wyborem ewolucji pokolenia %d."), *VariantNames[BestVariant], WorldGeneration + 1);
			Error.CorrectedClaimId = ChosenId;
			Error.Lesson = TEXT("Wariant odrzucony przez krytykę nie może sterować decyzją ewolucyjną.");
			Error.Severity = TEXT("low");
			Error.Generation = WorldGeneration + 1;
			SCIErrors.Add(Error);
			while (SCIErrors.Num() > 120)
			{
				SCIErrors.RemoveAt(0);
			}
		}
		Claim.StatusPl = GetSCIStatusDisplayName(Claim.Status);
		UpsertSCIClaim(Claim);
	}
	OnSCIUpdated.Broadcast();
}

void UNeonWorldSubsystem::SendDeedToCore(AActor* Player, ELastNeonDeed Deed, float MoralityScore)
{
	if (NeonCoreEndpoint.IsEmpty())
	{
		return; // tryb offline bety — lokalna symulacja powyżej wystarcza
	}

	TSharedPtr<FJsonObject> Payload = MakeShareable(new FJsonObject());
	Payload->SetStringField(TEXT("deed"), StaticEnum<ELastNeonDeed>()->GetNameStringByValue(static_cast<int64>(Deed)));
	Payload->SetNumberField(TEXT("morality"), MoralityScore);
	Payload->SetStringField(TEXT("player"), Player ? Player->GetName() : TEXT("unknown"));
	Payload->SetStringField(TEXT("timestamp"), FDateTime::UtcNow().ToIso8601());

	FString Body;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
	FJsonSerializer::Serialize(Payload.ToSharedRef(), Writer);

	LastDeedPlayer = Player;

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(NeonCoreEndpoint + TEXT("/deed"));
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetContentAsString(Body);
	Request->OnProcessRequestComplete().BindUObject(this, &UNeonWorldSubsystem::OnDeedResponse);
	Request->ProcessRequest();
}

void UNeonWorldSubsystem::OnDeedResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	if (!bWasSuccessful || !Response.IsValid() || Response->GetResponseCode() != 200)
	{
		// Rdzeń niedostępny — lokalna reakcja fabularna z OnPlayerDeed już zadziałała.
		return;
	}

	TSharedPtr<FJsonObject> Json;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
	if (!FJsonSerializer::Deserialize(Reader, Json) || !Json.IsValid())
	{
		return;
	}

	// Głos NEON-a z rdzenia świata.
	FString NeonMessage;
	if (Json->TryGetStringField(TEXT("neon_message"), NeonMessage) && !NeonMessage.IsEmpty())
	{
		OnNeonMessage.Broadcast(TEXT("NEON"), NeonMessage);
	}

	// Karma z odpowiedzi rdzenia (NEON jest karmą): lustro do KarmaComponent.
	const TSharedPtr<FJsonObject>* KarmaObj = nullptr;
	if (Json->TryGetObjectField(TEXT("karma"), KarmaObj) && KarmaObj && (*KarmaObj).IsValid())
	{
		if (AActor* Player = LastDeedPlayer.Get())
		{
			ApplyKarmaJson(Player, *KarmaObj);
		}
	}

	// Zadanie losu przydzielone przez rdzeń — trafia do QuestComponent gracza.
	const TSharedPtr<FJsonObject>* FateQuestObj = nullptr;
	if (Json->TryGetObjectField(TEXT("fate_quest"), FateQuestObj) && FateQuestObj && (*FateQuestObj).IsValid())
	{
		FString QuestId;
		if ((*FateQuestObj)->TryGetStringField(TEXT("quest_id"), QuestId) && !QuestId.IsEmpty())
		{
			if (AActor* Player = LastDeedPlayer.Get())
			{
				if (UQuestComponent* Quests = Player->FindComponentByClass<UQuestComponent>())
				{
					Quests->AcceptQuest(FName(*QuestId));
				}
			}
		}
	}
}

void UNeonWorldSubsystem::RequestWorldStateFromCore()
{
	if (NeonCoreEndpoint.IsEmpty())
	{
		return;
	}

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(NeonCoreEndpoint + TEXT("/world-state"));
	Request->SetVerb(TEXT("GET"));
	Request->OnProcessRequestComplete().BindUObject(this, &UNeonWorldSubsystem::OnCoreWorldStateResponse);
	Request->ProcessRequest();
}

void UNeonWorldSubsystem::OnCoreWorldStateResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	if (!bWasSuccessful || !Response.IsValid() || Response->GetResponseCode() != 200)
	{
		// Rdzeń niedostępny — świat działa dalej na lokalnej symulacji.
		return;
	}

	TSharedPtr<FJsonObject> Json;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
	if (!FJsonSerializer::Deserialize(Reader, Json) || !Json.IsValid())
	{
		return;
	}

	double Generation = 0.0;
	if (Json->TryGetNumberField(TEXT("generation"), Generation))
	{
		WorldGeneration = static_cast<int32>(Generation);
	}

	// Karma w /world-state (podsumowanie): pełny widok karmy lokalnego
	// gracza pobieramy z GET /karma (powroty karmy aktywują się w ewolucji).
	if (AActor* Player = LastDeedPlayer.Get())
	{
		RequestKarmaFromCore(ResolveCorePlayerName(Player));
	}

	const TSharedPtr<FJsonObject>* SCIObj = nullptr;
	if (Json->TryGetObjectField(TEXT("sci"), SCIObj) && SCIObj && (*SCIObj).IsValid())
	{
		FString Sentence;
		if ((*SCIObj)->TryGetStringField(TEXT("last_self_criticism"), Sentence) && !Sentence.IsEmpty())
		{
			LastSelfCriticismSentence = Sentence;
			OnSCIUpdated.Broadcast();
		}
	}

	const TArray<TSharedPtr<FJsonValue>>* SpeciesArray = nullptr;
	if (Json->TryGetArrayField(TEXT("species"), SpeciesArray))
	{
		Species.Reset();
		for (const TSharedPtr<FJsonValue>& Value : *SpeciesArray)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (Value->TryGetObject(Obj) && Obj && (*Obj).IsValid())
			{
				FNeonSpeciesState State;
				(*Obj)->TryGetStringField(TEXT("name"), State.Name);
				double Fitness = 1.0;
				if ((*Obj)->TryGetNumberField(TEXT("fitness"), Fitness))
				{
					State.Fitness = static_cast<float>(Fitness);
				}
				const TArray<TSharedPtr<FJsonValue>>* TraitsArray = nullptr;
				if ((*Obj)->TryGetArrayField(TEXT("traits"), TraitsArray))
				{
					for (const TSharedPtr<FJsonValue>& TraitValue : *TraitsArray)
					{
						FString Trait;
						if (TraitValue->TryGetString(Trait))
						{
							State.Traits.Add(Trait);
						}
					}
				}
				Species.Add(State);
			}
		}
	}

	// Portale z rdzenia NEON-a: NEON zamyka portale przy wydarzeniach.
	const TArray<TSharedPtr<FJsonValue>>* PortalsArray = nullptr;
	if (Json->TryGetArrayField(TEXT("portals"), PortalsArray))
	{
		// Księga odpowiedzialności: zapamiętaj wcześniej zamknięte
		// portale, by zarejestrować tylko nowe zamknięcia z rdzenia.
		TSet<FName> PreviouslyClosedPortals;
		for (const TPair<FName, FString>& Pair : ClosedPortals)
		{
			PreviouslyClosedPortals.Add(Pair.Key);
		}
		ClosedPortals.Reset();
		for (const TSharedPtr<FJsonValue>& Value : *PortalsArray)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!Value->TryGetObject(Obj) || !Obj)
			{
				continue;
			}
			FString PortalName;
			bool bOpen = true;
			if (!(*Obj)->TryGetStringField(TEXT("name"), PortalName))
			{
				continue;
			}
			(*Obj)->TryGetBoolField(TEXT("open"), bOpen);
			if (!bOpen)
			{
				FString Reason;
				(*Obj)->TryGetStringField(TEXT("closed_reason"), Reason);
				ClosedPortals.Add(FName(*PortalName),
					Reason.IsEmpty() ? TEXT("NEON zamknął ten portal.") : Reason);
			}
		}
		for (const TPair<FName, FString>& Pair : ClosedPortals)
		{
			if (!PreviouslyClosedPortals.Contains(Pair.Key))
			{
				RegisterPortalClosureDecision(Pair.Key, Pair.Value);
			}
		}
	}

	// Regiony świata z rdzenia (poziomy 0-10).
	const TArray<TSharedPtr<FJsonValue>>* RegionsArray = nullptr;
	if (Json->TryGetArrayField(TEXT("regions"), RegionsArray))
	{
		for (const TSharedPtr<FJsonValue>& Value : *RegionsArray)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!Value->TryGetObject(Obj) || !Obj || !(*Obj).IsValid())
			{
				continue;
			}
			FString RegionName;
			if (!(*Obj)->TryGetStringField(TEXT("region"), RegionName))
			{
				continue;
			}
			const int64 RegionValue = StaticEnum<ELastNeonRegion>()->GetValueByNameString(RegionName);
			if (RegionValue == INDEX_NONE)
			{
				continue;
			}
			const ELastNeonRegion Region = static_cast<ELastNeonRegion>(RegionValue);
			for (FNeonRegionState& State : Regions)
			{
				if (State.Region != Region)
				{
					continue;
				}
				double Level = 0.0;
				if ((*Obj)->TryGetNumberField(TEXT("neon_level"), Level)) { State.NeonLevel = FMath::Clamp(static_cast<int32>(Level), 0, 10); }
				if ((*Obj)->TryGetNumberField(TEXT("magic_level"), Level)) { State.MagicLevel = FMath::Clamp(static_cast<int32>(Level), 0, 10); }
				if ((*Obj)->TryGetNumberField(TEXT("danger"), Level)) { State.Danger = FMath::Clamp(static_cast<int32>(Level), 0, 10); }
				if ((*Obj)->TryGetNumberField(TEXT("vegetation"), Level)) { State.Vegetation = FMath::Clamp(static_cast<int32>(Level), 0, 10); }
				if ((*Obj)->TryGetNumberField(TEXT("seismic_activity"), Level)) { State.SeismicActivity = FMath::Clamp(static_cast<int32>(Level), 0, 10); }
			}
		}
	}

	// Wydarzenie dnia z rdzenia.
	const TSharedPtr<FJsonObject>* EventObj = nullptr;
	if (Json->TryGetObjectField(TEXT("event"), EventObj) && EventObj && (*EventObj).IsValid())
	{
		FNeonWorldEvent CoreEvent;
		(*EventObj)->TryGetStringField(TEXT("title"), CoreEvent.Title);
		(*EventObj)->TryGetStringField(TEXT("description"), CoreEvent.Description);
		FString EventRegion;
		if ((*EventObj)->TryGetStringField(TEXT("region"), EventRegion))
		{
			const int64 RegionValue = StaticEnum<ELastNeonRegion>()->GetValueByNameString(EventRegion);
			if (RegionValue != INDEX_NONE)
			{
				CoreEvent.Region = static_cast<ELastNeonRegion>(RegionValue);
			}
		}
		bool bSeismic = false;
		if ((*EventObj)->TryGetBoolField(TEXT("seismic"), bSeismic))
		{
			CoreEvent.bSeismic = bSeismic;
		}
		double EventMagnitude = 0.0;
		if ((*EventObj)->TryGetNumberField(TEXT("magnitude"), EventMagnitude))
		{
			CoreEvent.Magnitude = static_cast<float>(EventMagnitude);
		}
		CoreEvent.OccurredAt = FDateTime::Now();
		if (!CoreEvent.Title.IsEmpty())
		{
			TodaysEvent = CoreEvent;
			OnWorldEvent.Broadcast(TodaysEvent);
		}
	}

	if (UQBRAINSubsystem* QBRAIN = GetGameInstance()->GetSubsystem<UQBRAINSubsystem>())
	{
		QBRAIN->RefreshLocalAdminTimeline();
	}
}
