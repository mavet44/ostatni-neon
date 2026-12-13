#include "NPC/ReputationSubsystem.h"
#include "NPC/NPCCharacter.h"
#include "NPC/NPCPsychologyComponent.h"
#include "FateComponent.h"
#include "NeonWorldSubsystem.h"
#include "Emergent/EmergentSubsystem.h"
#include "PlayerAccountSubsystem.h"
#include "LastNeonPlayerState.h"
#include "World/WorldMapSubsystem.h"
#include "Containers/Ticker.h"
#include "Engine/GameInstance.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "GenericPlatform/GenericPlatformHttp.h"
#include "HttpModule.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	// Zniekształcenie plotki: złe wieści rosną, dobre maleją.
	constexpr float NegativeRumorDistortion = 1.15f;
	constexpr float PositiveRumorDistortion = 0.9f;
	// Siła plotki w regionie pochodzenia i spadek na każdy kolejny hop.
	constexpr float OriginRumorFactor = 0.6f;
	constexpr float RumorHopDecay = 0.55f;
	// Świeżość cache rdzenia NEON-a (sekundy sesji).
	constexpr float CoreCacheFreshSeconds = 120.0f;

	FString MakeBountyKey(const FString& PlayerName, ELastNeonRegion Region)
	{
		return PlayerName + TEXT("|") + StaticEnum<ELastNeonRegion>()->GetNameStringByValue(static_cast<int64>(Region));
	}

	EFatePath ParseFatePath(const FString& Name)
	{
		const int64 Value = StaticEnum<EFatePath>()->GetValueByNameString(Name);
		return Value == INDEX_NONE ? EFatePath::Neutral : static_cast<EFatePath>(Value);
	}
}

void UReputationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Ticker rdzenia zamiast timera świata: podsystem GameInstance żyje
	// także przed powstaniem świata (menu), a propagacja plotek potrzebuje
	// świata dopiero przy dostawie (TickReputation sam to sprawdza).
	TickerHandle = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateUObject(this, &UReputationSubsystem::TickReputation));
}

void UReputationSubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickerHandle);
	Super::Deinitialize();
}

float UReputationSubsystem::GetSessionTime() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetTimeSeconds() : 0.0f;
}

FString UReputationSubsystem::GetCoreEndpoint() const
{
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UNeonWorldSubsystem* Neon = GameInstance->GetSubsystem<UNeonWorldSubsystem>())
		{
			return Neon->NeonCoreEndpoint;
		}
	}
	return FString();
}

FString UReputationSubsystem::ResolvePlayerName(const AActor* PlayerActor)
{
	if (!PlayerActor)
	{
		return TEXT("unknown");
	}

	// Multiplayer: nazwa konta z replikowanego PlayerState (źródło prawdy serwera).
	if (const APawn* Pawn = Cast<APawn>(PlayerActor))
	{
		if (ALastNeonPlayerState* LastNeonState = Pawn->GetPlayerState<ALastNeonPlayerState>())
		{
			if (!LastNeonState->AccountName.IsEmpty())
			{
				return LastNeonState->AccountName;
			}
		}
		if (APlayerState* PlayerState = Pawn->GetPlayerState<APlayerState>())
		{
			const FString PlayerName = PlayerState->GetPlayerName();
			if (!PlayerName.IsEmpty())
			{
				return PlayerName;
			}
		}
	}

	// Single-player / host: bieżące konto lokalne dla lokalnego gracza.
	if (UWorld* World = PlayerActor->GetWorld())
	{
		if (PlayerActor == UGameplayStatics::GetPlayerCharacter(World, 0))
		{
			if (UGameInstance* GameInstance = World->GetGameInstance())
			{
				if (UPlayerAccountSubsystem* Accounts = GameInstance->GetSubsystem<UPlayerAccountSubsystem>())
				{
					if (Accounts->IsLoggedIn())
					{
						return Accounts->GetCurrentAccount().Username;
					}
				}
			}
		}
	}

	return PlayerActor->GetName();
}

TArray<ANPCCharacter*> UReputationSubsystem::GetAllNPCs() const
{
	TArray<ANPCCharacter*> Result;
	UWorld* World = GetWorld();
	if (!World)
	{
		return Result;
	}
	TArray<AActor*> Actors;
	UGameplayStatics::GetAllActorsOfClass(World, ANPCCharacter::StaticClass(), Actors);
	for (AActor* Actor : Actors)
	{
		if (ANPCCharacter* NPC = Cast<ANPCCharacter>(Actor))
		{
			if (!NPC->IsDead())
			{
				Result.Add(NPC);
			}
		}
	}
	return Result;
}

ELastNeonRegion UReputationSubsystem::GetRegionAt(FVector Location) const
{
	if (UWorld* World = GetWorld())
	{
		if (UWorldMapSubsystem* WorldMap = World->GetSubsystem<UWorldMapSubsystem>())
		{
			return WorldMap->GetRegionAtLocation(Location);
		}
	}
	return ELastNeonRegion::BielskoBiala;
}

ELastNeonRegion UReputationSubsystem::GetNPCRegion(const ANPCCharacter* NPC) const
{
	if (!NPC)
	{
		return ELastNeonRegion::BielskoBiala;
	}
	if (UWorld* World = GetWorld())
	{
		if (UWorldMapSubsystem* WorldMap = World->GetSubsystem<UWorldMapSubsystem>())
		{
			return WorldMap->GetRegionAtLocation(NPC->GetActorLocation());
		}
	}
	return NPC->HomeRegion;
}

TArray<ANPCCharacter*> UReputationSubsystem::GetNPCsInRegion(ELastNeonRegion Region) const
{
	TArray<ANPCCharacter*> Result;
	for (ANPCCharacter* NPC : GetAllNPCs())
	{
		if (GetNPCRegion(NPC) == Region)
		{
			Result.Add(NPC);
		}
	}
	return Result;
}

ANPCCharacter* UReputationSubsystem::FindNearestGuard(FVector Location, float SearchRadius) const
{
	ANPCCharacter* Nearest = nullptr;
	float NearestDistance = SearchRadius;
	for (ANPCCharacter* NPC : GetAllNPCs())
	{
		if (NPC->Role != ENPCRole::Guard)
		{
			continue;
		}
		const float Distance = FVector::Dist(NPC->GetActorLocation(), Location);
		if (Distance < NearestDistance)
		{
			NearestDistance = Distance;
			Nearest = NPC;
		}
	}
	return Nearest;
}

bool UReputationSubsystem::HasLineOfSight(const ANPCCharacter* NPC, const AActor* Target) const
{
	UWorld* World = GetWorld();
	if (!World || !NPC || !Target)
	{
		return false;
	}
	const FVector From = NPC->GetActorLocation() + FVector(0.0f, 0.0f, 60.0f);
	const FVector To = Target->GetActorLocation() + FVector(0.0f, 0.0f, 60.0f);

	FHitResult Hit;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(NPC);
	const bool bBlocked = World->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Params);
	return !bBlocked || Hit.GetActor() == Target;
}

TArray<ANPCCharacter*> UReputationSubsystem::FindWitnesses(AActor* Player, FVector Location) const
{
	TArray<ANPCCharacter*> Witnesses;
	for (ANPCCharacter* NPC : GetAllNPCs())
	{
		if (NPC == Player)
		{
			continue;
		}
		if (FVector::Dist(NPC->GetActorLocation(), Location) > WitnessRadius)
		{
			continue;
		}
		// Ofiara czynu (NPC przy graczu) widzi go zawsze; pozostali potrzebują linii wzroku.
		const bool bVeryClose = FVector::Dist(NPC->GetActorLocation(), Location) <= 300.0f;
		if (bVeryClose || HasLineOfSight(NPC, Player))
		{
			Witnesses.Add(NPC);
		}
	}
	return Witnesses;
}

void UReputationSubsystem::OnDeedCommitted(AActor* Player, ELastNeonDeed Deed, FVector Location)
{
	if (!Player)
	{
		return;
	}

	const FString PlayerName = ResolvePlayerName(Player);
	const ELastNeonRegion Region = GetRegionAt(Location);

	// Plotka powstaje od razu (świadkowie wiążą z nią swoje wspomnienie,
	// więc późniejsza dostawa do regionu ich nie zdubluje).
	FRumor Rumor;
	Rumor.RumorId = NextRumorId++;
	Rumor.PlayerName = PlayerName;
	Rumor.Deed = Deed;
	Rumor.OriginRegion = Region;
	Rumor.CreatedDays = UNPCPsychologyComponent::GetWorldTimeDays();
	Rumor.Strength = 1.0f;
	Rumor.CreatedSessionTime = GetSessionTime();
	Rumor.CurrentHop = -1;
	Rumors.Add(Rumor);

	// Świadkowie: pełna waga, zgłoszenie do rdzenia NEON-a.
	const TArray<ANPCCharacter*> Witnesses = FindWitnesses(Player, Location);
	for (ANPCCharacter* Witness : Witnesses)
	{
		if (UNPCPsychologyComponent* Psychology = Witness->PsychologyComponent)
		{
			Psychology->ObserveDeed(PlayerName, Deed, true, 1.0f, Region, Rumor.RumorId);
		}
		SendWitnessToCore(PlayerName, Deed, Region, Witness);
	}

	// Czyn mógł od razu wystawić (albo zdjąć) nagrodę w regionie.
	CheckBounty(PlayerName, Region);

	UE_LOG(LogTemp, Log, TEXT("Reputacja: czyn %s gracza %s w regionie %s — świadków: %d, plotka #%lld."),
		*StaticEnum<ELastNeonDeed>()->GetNameStringByValue(static_cast<int64>(Deed)),
		*PlayerName, *GetLastNeonRegionDisplayName(Region), Witnesses.Num(), Rumor.RumorId);
}

bool UReputationSubsystem::TickReputation(float DeltaTime)
{
	RumorTickAccumulator += DeltaTime;
	if (RumorTickAccumulator < 5.0f)
	{
		return true;
	}
	RumorTickAccumulator = 0.0f;

	if (GetWorld())
	{
		PropagateRumors(GetSessionTime());
	}
	return true;
}

void UReputationSubsystem::PropagateRumors(float NowSessionTime)
{
	// Propagacja liczona czasem sesji (beta: hop = 120 s); zanikanie siły
	// wspomnień liczy osobno NPCPsychologyComponent w dniach rzeczywistych.
	for (int32 Index = Rumors.Num() - 1; Index >= 0; --Index)
	{
		FRumor& Rumor = Rumors[Index];

		// Emergencja: krucza poczta plotek skraca czas hopa (kruki niosa plotki).
		float HopSeconds = RumorSpreadSecondsPerHop;
		if (UWorld* World = GetWorld())
		{
			if (UEmergentSubsystem* Emergent = World->GetSubsystem<UEmergentSubsystem>())
			{
				HopSeconds /= FMath::Max(0.25f, Emergent->GetRumorSpeedMultiplier());
			}
		}

		while (Rumor.CurrentHop < MaxRumorHops - 1)
		{
			const float NextHopTime = Rumor.CreatedSessionTime
				+ static_cast<float>(Rumor.CurrentHop + 2) * HopSeconds;
			if (NowSessionTime < NextHopTime)
			{
				break;
			}
			DeliverRumorHop(Rumor, Rumor.CurrentHop + 1);
		}

		// Plotka po ostatnim hopie żyje jeszcze chwilę (dedup u NPC działa
		// przez RumorId w pamięci, więc sama plotka może zniknąć).
		if (Rumor.CurrentHop >= MaxRumorHops - 1
			&& NowSessionTime > Rumor.CreatedSessionTime + MaxRumorHops * RumorSpreadSecondsPerHop + 300.0f)
		{
			Rumors.RemoveAt(Index);
		}
	}
}

void UReputationSubsystem::DeliverRumorHop(FRumor& Rumor, int32 HopIndex)
{
	UWorld* World = GetWorld();
	UWorldMapSubsystem* WorldMap = World ? World->GetSubsystem<UWorldMapSubsystem>() : nullptr;

	TArray<ELastNeonRegion> TargetRegions;
	if (HopIndex == 0)
	{
		TargetRegions.Add(Rumor.OriginRegion);
	}
	else
	{
		// Sąsiedzi frontu poprzedniego hopa, którzy jeszcze nie słyszeli plotki.
		for (const ELastNeonRegion FrontierRegion : Rumor.FrontierRegions)
		{
			const TArray<ELastNeonRegion> Neighbors = WorldMap
				? WorldMap->GetNeighborRegions(FrontierRegion) : TArray<ELastNeonRegion>();
			for (const ELastNeonRegion Neighbor : Neighbors)
			{
				if (!Rumor.DeliveredRegions.Contains(Neighbor))
				{
					TargetRegions.AddUnique(Neighbor);
				}
			}
		}
	}

	// Siła hopa: region pochodzenia 0.6 x zniekształcenie znakiem czynu,
	// każdy kolejny hop słabszy x0.55.
	const float Weight = UFateComponent::GetDeedWeight(Rumor.Deed);
	if (HopIndex == 0)
	{
		const float Distortion = Weight < 0.0f ? NegativeRumorDistortion : PositiveRumorDistortion;
		Rumor.Strength = FMath::Clamp(OriginRumorFactor * Distortion, 0.0f, 1.0f);
	}
	else
	{
		Rumor.Strength = FMath::Clamp(Rumor.Strength * RumorHopDecay, 0.0f, 1.0f);
	}

	const FString SourceName = FString::Printf(TEXT("Plotka z regionu %s"),
		*GetLastNeonRegionDisplayName(Rumor.OriginRegion));

	for (const ELastNeonRegion TargetRegion : TargetRegions)
	{
		for (ANPCCharacter* NPC : GetNPCsInRegion(TargetRegion))
		{
			if (UNPCPsychologyComponent* Psychology = NPC->PsychologyComponent)
			{
				// Dedup po RumorId: świadkowie i NPC, którzy już słyszeli, pomijają plotkę.
				Psychology->HearRumor(Rumor.PlayerName, Rumor.Deed, Rumor.Strength, TargetRegion, SourceName, Rumor.RumorId);
			}
		}
		Rumor.DeliveredRegions.AddUnique(TargetRegion);
		OnRumorSpread.Broadcast(Rumor.RumorId, TargetRegion);
		CheckBounty(Rumor.PlayerName, TargetRegion);
	}

	Rumor.FrontierRegions = TargetRegions;
	Rumor.CurrentHop = HopIndex;
}

bool UReputationSubsystem::HasFreshCoreJudgment(const FString& PlayerName, ELastNeonRegion Region) const
{
	const FCoreReputationCache* Cache = CoreCache.Find(PlayerName);
	if (!Cache)
	{
		return false;
	}
	if (GetSessionTime() - Cache->FetchedSessionTime > CoreCacheFreshSeconds)
	{
		return false;
	}
	return Cache->Regions.Contains(Region);
}

FNPCPlayerJudgment UReputationSubsystem::GetPerceivedJudgment(const FString& PlayerName, ELastNeonRegion Region) const
{
	// Rdzeń NEON-a jest źródłem prawdy reputacji między sesjami.
	if (HasFreshCoreJudgment(PlayerName, Region))
	{
		return CoreCache.Find(PlayerName)->Regions.FindRef(Region);
	}

	// Model lokalny: średnia ocen NPC regionu ważona pewnością oceny.
	FNPCPlayerJudgment Aggregate;
	float WeightedSum = 0.0f;
	float TotalWeight = 0.0f;
	float ConfidenceSum = 0.0f;
	int32 ContributorCount = 0;

	for (ANPCCharacter* NPC : GetNPCsInRegion(Region))
	{
		if (!NPC->PsychologyComponent)
		{
			continue;
		}
		const FNPCPlayerJudgment Judgment = NPC->PsychologyComponent->EvaluatePlayer(PlayerName);
		if (Judgment.KnownDeedCount == 0)
		{
			continue;
		}
		const float Weight = FMath::Max(Judgment.Confidence, 0.05f);
		WeightedSum += Judgment.PerceivedMorality * Weight;
		TotalWeight += Weight;
		ConfidenceSum += Judgment.Confidence;
		ContributorCount++;
		Aggregate.KnownDeedCount += Judgment.KnownDeedCount;
		Aggregate.WitnessedDeedCount += Judgment.WitnessedDeedCount;
	}

	if (TotalWeight > 0.0f)
	{
		Aggregate.PerceivedMorality = FMath::Clamp(WeightedSum / TotalWeight, -100.0f, 100.0f);
		Aggregate.Confidence = FMath::Clamp(ConfidenceSum / FMath::Max(1, ContributorCount), 0.0f, 1.0f);
	}
	Aggregate.PerceivedPath = GetFatePathFromMorality(Aggregate.PerceivedMorality);
	return Aggregate;
}

float UReputationSubsystem::GetPerceivedMorality(const FString& PlayerName, ELastNeonRegion Region) const
{
	return GetPerceivedJudgment(PlayerName, Region).PerceivedMorality;
}

bool UReputationSubsystem::IsBountyActive(const FString& PlayerName, ELastNeonRegion Region) const
{
	if (const FCoreReputationCache* Cache = CoreCache.Find(PlayerName))
	{
		if (GetSessionTime() - Cache->FetchedSessionTime <= CoreCacheFreshSeconds)
		{
			return Cache->BountyRegions.Contains(Region);
		}
	}
	return GetPerceivedMorality(PlayerName, Region) <= BountyMoralityThreshold;
}

TArray<ELastNeonRegion> UReputationSubsystem::GetBountyRegions(const FString& PlayerName) const
{
	TArray<ELastNeonRegion> Result;
	if (const FCoreReputationCache* Cache = CoreCache.Find(PlayerName))
	{
		if (GetSessionTime() - Cache->FetchedSessionTime <= CoreCacheFreshSeconds)
		{
			for (const ELastNeonRegion Region : Cache->BountyRegions)
			{
				Result.Add(Region);
			}
			return Result;
		}
	}
	for (int32 Index = 0; Index < 19; ++Index)
	{
		const ELastNeonRegion Region = static_cast<ELastNeonRegion>(Index);
		if (IsBountyActive(PlayerName, Region))
		{
			Result.Add(Region);
		}
	}
	return Result;
}

void UReputationSubsystem::CheckBounty(const FString& PlayerName, ELastNeonRegion Region)
{
	const FString Key = MakeBountyKey(PlayerName, Region);
	const bool bActive = IsBountyActive(PlayerName, Region);
	if (bActive && !ActiveBountyKeys.Contains(Key))
	{
		ActiveBountyKeys.Add(Key);
		OnBountyIssued.Broadcast(PlayerName, Region);
		UE_LOG(LogTemp, Log, TEXT("Reputacja: nagroda za gracza %s w regionie %s (postrzegana moralność %.0f)."),
			*PlayerName, *GetLastNeonRegionDisplayName(Region), GetPerceivedMorality(PlayerName, Region));
	}
	else if (!bActive && ActiveBountyKeys.Contains(Key))
	{
		ActiveBountyKeys.Remove(Key);
		OnBountyLifted.Broadcast(PlayerName, Region);
		UE_LOG(LogTemp, Log, TEXT("Reputacja: nagroda za gracza %s w regionie %s zdjęta (odkupienie działa)."),
			*PlayerName, *GetLastNeonRegionDisplayName(Region));
	}
}

FTruthVsReputation UReputationSubsystem::GetTruthVsReputation(const FString& PlayerName, ELastNeonRegion Region) const
{
	FTruthVsReputation Result;
	Result.PlayerName = PlayerName;
	Result.Region = Region;

	// Prawda: FateComponent gracza w świecie; bez gracza w świecie — cache rdzenia.
	bool bTruthFound = false;
	if (UWorld* World = GetWorld())
	{
		if (AGameStateBase* GameState = World->GetGameState())
		{
			for (APlayerState* PlayerState : GameState->PlayerArray)
			{
				APawn* Pawn = PlayerState ? PlayerState->GetPawn() : nullptr;
				if (!Pawn || ResolvePlayerName(Pawn) != PlayerName)
				{
					continue;
				}
				if (UFateComponent* Fate = Pawn->FindComponentByClass<UFateComponent>())
				{
					Result.TrueMorality = Fate->MoralityScore;
					Result.TruePath = Fate->GetFatePath();
					bTruthFound = true;
				}
				break;
			}
		}
	}
	if (!bTruthFound)
	{
		if (const FCoreReputationCache* Cache = CoreCache.Find(PlayerName))
		{
			Result.TrueMorality = Cache->TrueMorality;
			Result.TruePath = Cache->TruePath;
		}
	}

	const FNPCPlayerJudgment Perceived = GetPerceivedJudgment(PlayerName, Region);
	Result.PerceivedMorality = Perceived.PerceivedMorality;
	Result.PerceivedPath = Perceived.PerceivedPath;
	Result.Confidence = Perceived.Confidence;
	Result.bBountyActive = IsBountyActive(PlayerName, Region);
	return Result;
}

void UReputationSubsystem::SendWitnessToCore(const FString& PlayerName, ELastNeonDeed Deed, ELastNeonRegion Region, const ANPCCharacter* Witness)
{
	const FString Endpoint = GetCoreEndpoint();
	if (Endpoint.IsEmpty() || !Witness)
	{
		return; // tryb offline: lokalny model reputacji działa bez rdzenia
	}

	TSharedPtr<FJsonObject> Payload = MakeShareable(new FJsonObject());
	Payload->SetStringField(TEXT("player"), PlayerName);
	Payload->SetStringField(TEXT("deed"), StaticEnum<ELastNeonDeed>()->GetNameStringByValue(static_cast<int64>(Deed)));
	Payload->SetStringField(TEXT("region"), StaticEnum<ELastNeonRegion>()->GetNameStringByValue(static_cast<int64>(Region)));
	Payload->SetStringField(TEXT("witness_id"), Witness->NPCId.ToString());
	Payload->SetStringField(TEXT("witness_name"), Witness->DisplayName);
	Payload->SetBoolField(TEXT("personal"), true);
	Payload->SetNumberField(TEXT("strength"), 1.0);

	FString Body;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
	FJsonSerializer::Serialize(Payload.ToSharedRef(), Writer);

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Endpoint + TEXT("/witness"));
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetContentAsString(Body);
	Request->OnProcessRequestComplete().BindUObject(this, &UReputationSubsystem::OnWitnessResponse);
	Request->ProcessRequest();
}

void UReputationSubsystem::OnWitnessResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	if (!bWasSuccessful || !Response.IsValid() || Response->GetResponseCode() != 200)
	{
		return; // rdzeń niedostępny — świadek zapamiętał czyn lokalnie
	}
}

void UReputationSubsystem::FetchReputationFromCore(const FString& PlayerName)
{
	const FString Endpoint = GetCoreEndpoint();
	if (Endpoint.IsEmpty() || PlayerName.IsEmpty())
	{
		OnReputationFetched.Broadcast(PlayerName, false);
		return;
	}

	LastFetchPlayerName = PlayerName;
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Endpoint + TEXT("/reputation?player=") + FGenericPlatformHttp::UrlEncode(PlayerName));
	Request->SetVerb(TEXT("GET"));
	Request->OnProcessRequestComplete().BindUObject(this, &UReputationSubsystem::OnReputationResponse);
	Request->ProcessRequest();
}

void UReputationSubsystem::OnReputationResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	const FString PlayerName = LastFetchPlayerName;
	if (!bWasSuccessful || !Response.IsValid() || Response->GetResponseCode() != 200)
	{
		// Rdzeń niedostępny — obowiązuje lokalny model reputacji.
		OnReputationFetched.Broadcast(PlayerName, false);
		return;
	}

	TSharedPtr<FJsonObject> Json;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
	if (!FJsonSerializer::Deserialize(Reader, Json) || !Json.IsValid())
	{
		OnReputationFetched.Broadcast(PlayerName, false);
		return;
	}

	FCoreReputationCache Cache;
	Cache.FetchedSessionTime = GetSessionTime();

	double TrueMorality = 0.0;
	if (Json->TryGetNumberField(TEXT("true_morality"), TrueMorality))
	{
		Cache.TrueMorality = FMath::Clamp(static_cast<float>(TrueMorality), -100.0f, 100.0f);
	}
	FString TruePathName;
	if (Json->TryGetStringField(TEXT("true_fate_path"), TruePathName))
	{
		Cache.TruePath = ParseFatePath(TruePathName);
	}
	else
	{
		Cache.TruePath = GetFatePathFromMorality(Cache.TrueMorality);
	}

	// regions: { "BielskoBiala": {perceived_morality, perceived_path, confidence}, ... }
	const TSharedPtr<FJsonObject>* RegionsObj = nullptr;
	if (Json->TryGetObjectField(TEXT("regions"), RegionsObj) && RegionsObj && (*RegionsObj).IsValid())
	{
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Entry : (*RegionsObj)->Values)
		{
			const int64 RegionValue = StaticEnum<ELastNeonRegion>()->GetValueByNameString(Entry.Key);
			if (RegionValue == INDEX_NONE)
			{
				continue;
			}
			const TSharedPtr<FJsonObject>* RegionObj = nullptr;
			if (!Entry.Value->TryGetObject(RegionObj) || !RegionObj || !(*RegionObj).IsValid())
			{
				continue;
			}
			FNPCPlayerJudgment Judgment;
			double Number = 0.0;
			if ((*RegionObj)->TryGetNumberField(TEXT("perceived_morality"), Number))
			{
				Judgment.PerceivedMorality = FMath::Clamp(static_cast<float>(Number), -100.0f, 100.0f);
			}
			FString PathName;
			if ((*RegionObj)->TryGetStringField(TEXT("perceived_path"), PathName))
			{
				Judgment.PerceivedPath = ParseFatePath(PathName);
			}
			else
			{
				Judgment.PerceivedPath = GetFatePathFromMorality(Judgment.PerceivedMorality);
			}
			if ((*RegionObj)->TryGetNumberField(TEXT("confidence"), Number))
			{
				Judgment.Confidence = FMath::Clamp(static_cast<float>(Number), 0.0f, 1.0f);
			}
			Cache.Regions.Add(static_cast<ELastNeonRegion>(RegionValue), Judgment);
		}
	}

	// bounty: {active: bool, regions: ["Krakow", ...]}
	const TSharedPtr<FJsonObject>* BountyObj = nullptr;
	if (Json->TryGetObjectField(TEXT("bounty"), BountyObj) && BountyObj && (*BountyObj).IsValid())
	{
		(*BountyObj)->TryGetBoolField(TEXT("active"), Cache.bBountyActive);
		const TArray<TSharedPtr<FJsonValue>>* BountyRegions = nullptr;
		if ((*BountyObj)->TryGetArrayField(TEXT("regions"), BountyRegions))
		{
			for (const TSharedPtr<FJsonValue>& Value : *BountyRegions)
			{
				FString RegionName;
				if (Value->TryGetString(RegionName))
				{
					const int64 RegionValue = StaticEnum<ELastNeonRegion>()->GetValueByNameString(RegionName);
					if (RegionValue != INDEX_NONE)
					{
						Cache.BountyRegions.Add(static_cast<ELastNeonRegion>(RegionValue));
					}
				}
			}
		}
	}

	CoreCache.Add(PlayerName, Cache);
	for (const TPair<ELastNeonRegion, FNPCPlayerJudgment>& Entry : Cache.Regions)
	{
		CheckBounty(PlayerName, Entry.Key);
	}
	OnReputationFetched.Broadcast(PlayerName, true);
}

TArray<FNPCSaveState> UReputationSubsystem::CollectNPCSaveStates() const
{
	TArray<FNPCSaveState> States;
	for (ANPCCharacter* NPC : GetAllNPCs())
	{
		if (NPC->PsychologyComponent)
		{
			States.Add(NPC->PsychologyComponent->GetSaveState());
		}
	}
	return States;
}

void UReputationSubsystem::SetPendingNPCSaveStates(const TArray<FNPCSaveState>& States)
{
	PendingNPCStates.Reset();
	for (const FNPCSaveState& State : States)
	{
		PendingNPCStates.Add(State.NPCId, State);
	}

	// NPC już w świecie dostają stan od razu; późniejsze spawny pytają w BeginPlay.
	for (ANPCCharacter* NPC : GetAllNPCs())
	{
		FNPCSaveState State;
		if (NPC->PsychologyComponent && TryGetPendingNPCState(NPC->NPCId, State))
		{
			NPC->PsychologyComponent->RestoreSaveState(State);
		}
	}
}

bool UReputationSubsystem::TryGetPendingNPCState(FName NPCId, FNPCSaveState& OutState) const
{
	const FNPCSaveState* State = PendingNPCStates.Find(NPCId);
	if (!State)
	{
		return false;
	}
	OutState = *State;
	return true;
}
