#include "METASeed/MetaSeedSubsystem.h"
#include "NeonWorldSubsystem.h"
#include "QBRAIN/QBRAINSubsystem.h"
#include "HttpModule.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

void UMetaSeedSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	BuildLocalCycleReport();
}

UNeonWorldSubsystem* UMetaSeedSubsystem::GetNeon() const
{
	return GetGameInstance() ? GetGameInstance()->GetSubsystem<UNeonWorldSubsystem>() : nullptr;
}

FString UMetaSeedSubsystem::GetCoreEndpoint() const
{
	if (UNeonWorldSubsystem* Neon = GetNeon())
	{
		return Neon->NeonCoreEndpoint;
	}
	return FString();
}

void UMetaSeedSubsystem::SendGet(const FString& Path, void (UMetaSeedSubsystem::*Callback)(FHttpRequestPtr, FHttpResponsePtr, bool))
{
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(GetCoreEndpoint() + Path);
	Request->SetVerb(TEXT("GET"));
	Request->SetHeader(TEXT("Accept"), TEXT("application/json"));
	Request->OnProcessRequestComplete().BindUObject(this, Callback);
	Request->ProcessRequest();
}

void UMetaSeedSubsystem::SendPostJson(const FString& Path, const FString& Body, void (UMetaSeedSubsystem::*Callback)(FHttpRequestPtr, FHttpResponsePtr, bool))
{
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(GetCoreEndpoint() + Path);
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetContentAsString(Body);
	Request->OnProcessRequestComplete().BindUObject(this, Callback);
	Request->ProcessRequest();
}

void UMetaSeedSubsystem::RunCognitiveCycle(int32 Generations)
{
	if (GetCoreEndpoint().IsEmpty())
	{
		BuildLocalCycleReport();
		OnCycleCompleted.Broadcast(LastCycleReport);
		return;
	}
	TSharedPtr<FJsonObject> Payload = MakeShareable(new FJsonObject());
	Payload->SetNumberField(TEXT("generations"), FMath::Clamp(Generations, 1, 25));
	FString Body;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
	FJsonSerializer::Serialize(Payload.ToSharedRef(), Writer);
	SendPostJson(TEXT("/metaseed/cycle"), Body, &UMetaSeedSubsystem::OnCycleResponse);
}

void UMetaSeedSubsystem::RequestPlan()
{
	if (GetCoreEndpoint().IsEmpty())
	{
		OnPlanUpdated.Broadcast(LastPlan);
		return;
	}
	SendGet(TEXT("/metaseed/plan"), &UMetaSeedSubsystem::OnPlanResponse);
}

void UMetaSeedSubsystem::RequestState()
{
	if (GetCoreEndpoint().IsEmpty())
	{
		BuildLocalCycleReport();
		return;
	}
	SendGet(TEXT("/metaseed/state"), &UMetaSeedSubsystem::OnStateResponse);
}

FMetaSeedWeights UMetaSeedSubsystem::ParseWeights(const TSharedPtr<FJsonObject>& WeightsObject)
{
	FMetaSeedWeights Parsed;
	if (WeightsObject.IsValid())
	{
		Parsed.SeismicCaution = static_cast<float>(WeightsObject->GetNumberField(TEXT("seismic_caution")));
		Parsed.StoryAdaptivity = static_cast<float>(WeightsObject->GetNumberField(TEXT("story_adaptivity")));
		Parsed.EvolutionBoldness = static_cast<float>(WeightsObject->GetNumberField(TEXT("evolution_boldness")));
		Parsed.ReputationTrust = static_cast<float>(WeightsObject->GetNumberField(TEXT("reputation_trust")));
	}
	return Parsed;
}

FMetaSeedPlan UMetaSeedSubsystem::ParsePlan(const TSharedPtr<FJsonObject>& PlanObject)
{
	FMetaSeedPlan Parsed;
	if (!PlanObject.IsValid())
	{
		return Parsed;
	}
	Parsed.bAvailable = true;
	Parsed.Generation = static_cast<int32>(PlanObject->GetNumberField(TEXT("generation")));
	Parsed.EvolutionVariant = PlanObject->GetStringField(TEXT("evolution_variant"));
	Parsed.EvolutionVariantIndex = static_cast<int32>(PlanObject->GetNumberField(TEXT("evolution_variant_index")));
	const TArray<TSharedPtr<FJsonValue>>* Goals = nullptr;
	if (PlanObject->TryGetArrayField(TEXT("goals"), Goals) && Goals)
	{
		for (const TSharedPtr<FJsonValue>& Goal : *Goals)
		{
			Parsed.Goals.Add(Goal->AsString());
		}
	}
	const TArray<TSharedPtr<FJsonValue>>* Actions = nullptr;
	if (PlanObject->TryGetArrayField(TEXT("actions"), Actions) && Actions)
	{
		for (const TSharedPtr<FJsonValue>& ActionValue : *Actions)
		{
			const TSharedPtr<FJsonObject> Action = ActionValue->AsObject();
			if (!Action.IsValid())
			{
				continue;
			}
			FMetaSeedPlannedAction Planned;
			Action->TryGetStringField(TEXT("type"), Planned.Type);
			Action->TryGetStringField(TEXT("id"), Planned.Id);
			Action->TryGetStringField(TEXT("region"), Planned.Region);
			Action->TryGetStringField(TEXT("player"), Planned.Player);
			Action->TryGetStringField(TEXT("reason"), Planned.Reason);
			Parsed.Actions.Add(Planned);
		}
	}
	return Parsed;
}

void UMetaSeedSubsystem::OnCycleResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	if (!bWasSuccessful || !Response.IsValid() || Response->GetResponseCode() != 200)
	{
		BuildLocalCycleReport();
		OnCycleCompleted.Broadcast(LastCycleReport);
		return;
	}
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		BuildLocalCycleReport();
		OnCycleCompleted.Broadcast(LastCycleReport);
		return;
	}

	FMetaSeedCycleReport Report;
	Report.bAvailable = true;
	Report.CycleId = static_cast<int32>(Root->GetNumberField(TEXT("cycle_id")));
	Report.Generation = static_cast<int32>(Root->GetNumberField(TEXT("generation")));
	CycleCount = Report.CycleId;
	bLastCycleFromCore = true;

	const TSharedPtr<FJsonObject> Layers = Root->GetObjectField(TEXT("layers"));
	if (Layers.IsValid())
	{
		const TSharedPtr<FJsonObject> Perception = Layers->GetObjectField(TEXT("perception"));
		if (Perception.IsValid())
		{
			const TArray<TSharedPtr<FJsonValue>>* Fresh = nullptr;
			if (Perception->TryGetArrayField(TEXT("fresh_observations"), Fresh) && Fresh)
			{
				Report.FreshObservations = Fresh->Num();
			}
		}
		const TSharedPtr<FJsonObject> Memory = Layers->GetObjectField(TEXT("memory"));
		if (Memory.IsValid())
		{
			Report.EpisodicMemoryTotal = static_cast<int32>(Memory->GetNumberField(TEXT("episodic_total")));
		}
		const TSharedPtr<FJsonObject> Reasoning = Layers->GetObjectField(TEXT("reasoning"));
		if (Reasoning.IsValid())
		{
			const TArray<TSharedPtr<FJsonValue>>* Conclusions = nullptr;
			if (Reasoning->TryGetArrayField(TEXT("conclusions"), Conclusions) && Conclusions)
			{
				for (const TSharedPtr<FJsonValue>& Value : *Conclusions)
				{
					const TSharedPtr<FJsonObject> Item = Value->AsObject();
					if (!Item.IsValid())
					{
						continue;
					}
					FMetaSeedConclusion Conclusion;
					Item->TryGetStringField(TEXT("subject"), Conclusion.Subject);
					Item->TryGetStringField(TEXT("claim"), Conclusion.Claim);
					Conclusion.Confidence = static_cast<float>(Item->GetNumberField(TEXT("confidence")));
					Report.Conclusions.Add(Conclusion);
				}
			}
		}
		Report.Plan = ParsePlan(Layers->GetObjectField(TEXT("planning")));
		const TSharedPtr<FJsonObject> Reflection = Layers->GetObjectField(TEXT("reflection"));
		if (Reflection.IsValid())
		{
			Report.VerifiedClaims = static_cast<int32>(Reflection->GetNumberField(TEXT("verified")));
			Report.CorrectedClaims = static_cast<int32>(Reflection->GetNumberField(TEXT("corrected")));
			Report.HypothesisClaims = static_cast<int32>(Reflection->GetNumberField(TEXT("hypotheses")));
			Reflection->TryGetStringField(TEXT("self_critique_sentence"), Report.SelfCritiqueSentence);
		}
		const TSharedPtr<FJsonObject> Learning = Layers->GetObjectField(TEXT("learning"));
		if (Learning.IsValid())
		{
			Report.Weights = ParseWeights(Learning->GetObjectField(TEXT("weights")));
		}
	}

	LastCycleReport = Report;
	LastPlan = Report.Plan;
	Weights = Report.Weights;
	OnPlanUpdated.Broadcast(LastPlan);
	OnCycleCompleted.Broadcast(LastCycleReport);
}

void UMetaSeedSubsystem::OnPlanResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	if (bWasSuccessful && Response.IsValid() && Response->GetResponseCode() == 200)
	{
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
		if (FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
		{
			LastPlan = ParsePlan(Root->GetObjectField(TEXT("plan")));
			Weights = ParseWeights(Root->GetObjectField(TEXT("weights")));
		}
	}
	OnPlanUpdated.Broadcast(LastPlan);
}

void UMetaSeedSubsystem::OnStateResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	if (bWasSuccessful && Response.IsValid() && Response->GetResponseCode() == 200)
	{
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
		if (FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
		{
			CycleCount = static_cast<int32>(Root->GetNumberField(TEXT("cycle_count")));
			const TSharedPtr<FJsonObject> Layers = Root->GetObjectField(TEXT("layers"));
			if (Layers.IsValid())
			{
				const TSharedPtr<FJsonObject> Learning = Layers->GetObjectField(TEXT("learning"));
				if (Learning.IsValid())
				{
					Weights = ParseWeights(Learning->GetObjectField(TEXT("weights")));
				}
			}
		}
	}
}

FMetaSeedCycleReport UMetaSeedSubsystem::BuildLocalCycleReport()
{
	// Fallback offline: cykl zastępczy z lokalnego stanu NEON-a i Q-BRAIN.
	FMetaSeedCycleReport Report;
	Report.bAvailable = true;
	Report.CycleId = CycleCount;
	bLastCycleFromCore = false;

	if (UNeonWorldSubsystem* Neon = GetNeon())
	{
		Report.Generation = Neon->WorldGeneration;
	}
	if (UQBRAINSubsystem* QBRAIN = GetGameInstance() ? GetGameInstance()->GetSubsystem<UQBRAINSubsystem>() : nullptr)
	{
		Report.Plan.bAvailable = true;
		Report.Plan.Generation = Report.Generation;
		Report.Plan.Goals = {TEXT("utrzymać równowagę świata"), TEXT("dostroić fabułę do czynów graczy")};
		Report.Plan.EvolutionVariant = QBRAIN->RecommendedVariant == EQBRAINVariant::Gentle
			? TEXT("łagodny")
			: (QBRAIN->RecommendedVariant == EQBRAINVariant::Bold ? TEXT("odważny") : TEXT("zrównoważony"));
		Report.Plan.EvolutionVariantIndex = static_cast<int32>(QBRAIN->RecommendedVariant);
	}
	FMetaSeedConclusion Offline;
	Offline.Subject = TEXT("METASeed");
	Offline.Claim = TEXT("Cykl lokalny (offline): rdzeń NEON-a niedostępny, plan oparty o lokalną projekcję Q-BRAIN.");
	Offline.Confidence = 0.4f;
	Offline.ReflectionStatus = TEXT("hypothesis");
	Report.Conclusions.Add(Offline);
	Report.HypothesisClaims = 1;
	Report.SelfCritiqueSentence = TEXT("Samokrytyka METASeed (offline): wnioski lokalne traktuję jako hipotezy do weryfikacji po powrocie rdzenia.");
	Report.Weights = Weights;

	LastCycleReport = Report;
	LastPlan = Report.Plan;
	return Report;
}

FString UMetaSeedSubsystem::GetAdminCycleText() const
{
	const FMetaSeedCycleReport& Report = LastCycleReport;
	FString Text;
	Text += FString::Printf(TEXT("METASeed — cykl poznawczy #%d (pokolenie %d)%s\n"),
		Report.CycleId, Report.Generation, bLastCycleFromCore ? TEXT("") : TEXT(" [offline]"));
	Text += FString::Printf(TEXT("Percepcja: %d nowych obserwacji\n"), Report.FreshObservations);
	Text += FString::Printf(TEXT("Pamięć: %d epizodów\n"), Report.EpisodicMemoryTotal);
	Text += TEXT("Rozumowanie:\n");
	for (const FMetaSeedConclusion& Conclusion : Report.Conclusions)
	{
		Text += FString::Printf(TEXT("  - %s (pewność %.2f)\n"), *Conclusion.Claim, Conclusion.Confidence);
	}
	Text += FString::Printf(TEXT("Plan: wariant ewolucji %s, %d działań\n"),
		*Report.Plan.EvolutionVariant, Report.Plan.Actions.Num());
	for (const FMetaSeedPlannedAction& Action : Report.Plan.Actions)
	{
		Text += FString::Printf(TEXT("  - %s %s %s (%s)\n"), *Action.Type, *Action.Id, *Action.Region, *Action.Reason);
	}
	Text += FString::Printf(TEXT("Refleksja SCI: zweryfikowane %d, poprawione %d, hipotezy %d\n"),
		Report.VerifiedClaims, Report.CorrectedClaims, Report.HypothesisClaims);
	Text += Report.SelfCritiqueSentence + TEXT("\n");
	Text += FString::Printf(TEXT("Uczenie — wagi: sejsmika %.2f, fabuła %.2f, ewolucja %.2f, reputacja %.2f"),
		Report.Weights.SeismicCaution, Report.Weights.StoryAdaptivity,
		Report.Weights.EvolutionBoldness, Report.Weights.ReputationTrust);
	return Text;
}
