#include "Responsibility/ResponsibilitySubsystem.h"
#include "NeonWorldSubsystem.h"
#include "QBRAIN/QBRAINSubsystem.h"
#include "HttpModule.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Misc/SecureHash.h"

namespace
{
	/** Wartość liczbowa pola JSON jako float (bezpieczny odczyt double). */
	float JsonFloat(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field, float DefaultValue = 0.0f)
	{
		double Value = DefaultValue;
		if (Object.IsValid())
		{
			Object->TryGetNumberField(Field, Value);
		}
		return static_cast<float>(Value);
	}

	int32 JsonInt(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field, int32 DefaultValue = 0)
	{
		double Value = DefaultValue;
		if (Object.IsValid())
		{
			Object->TryGetNumberField(Field, Value);
		}
		return static_cast<int32>(Value);
	}

	/** Odpowiedź rdzenia jest poprawna tylko przy HTTP 200 i ok != false. */
	bool IsCoreResponseOk(FHttpResponsePtr Response, bool bWasSuccessful)
	{
		if (!bWasSuccessful || !Response.IsValid() || Response->GetResponseCode() != 200)
		{
			return false;
		}
		TSharedPtr<FJsonObject> Root;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
		{
			return false;
		}
		bool bOk = true;
		if (Root->TryGetBoolField(TEXT("ok"), bOk))
		{
			return bOk;
		}
		return true;
	}

	/** Krótki hash do wyświetlania w księdze admina. */
	FString ShortHash(const FString& Hash)
	{
		return Hash.Len() > 12 ? Hash.Left(12) + TEXT("…") : Hash;
	}
}

void UResponsibilitySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<UNeonWorldSubsystem>();
	Super::Initialize(Collection);
	LastLocalHash = GenesisHash();
	RefreshLocalStatus();
}

UNeonWorldSubsystem* UResponsibilitySubsystem::GetNeon() const
{
	return GetGameInstance() ? GetGameInstance()->GetSubsystem<UNeonWorldSubsystem>() : nullptr;
}

UQBRAINSubsystem* UResponsibilitySubsystem::GetQBRAIN() const
{
	return GetGameInstance() ? GetGameInstance()->GetSubsystem<UQBRAINSubsystem>() : nullptr;
}

FString UResponsibilitySubsystem::GetCoreEndpoint() const
{
	if (UNeonWorldSubsystem* Neon = GetNeon())
	{
		return Neon->NeonCoreEndpoint;
	}
	return FString();
}

int32 UResponsibilitySubsystem::GetCurrentGeneration() const
{
	if (UNeonWorldSubsystem* Neon = GetNeon())
	{
		return Neon->WorldGeneration;
	}
	return 0;
}

void UResponsibilitySubsystem::SendGet(const FString& Path, void (UResponsibilitySubsystem::*Callback)(FHttpRequestPtr, FHttpResponsePtr, bool))
{
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(GetCoreEndpoint() + Path);
	Request->SetVerb(TEXT("GET"));
	Request->SetHeader(TEXT("Accept"), TEXT("application/json"));
	Request->OnProcessRequestComplete().BindUObject(this, Callback);
	Request->ProcessRequest();
}

void UResponsibilitySubsystem::SendPostJson(const FString& Path, const FString& Body, void (UResponsibilitySubsystem::*Callback)(FHttpRequestPtr, FHttpResponsePtr, bool))
{
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(GetCoreEndpoint() + Path);
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetContentAsString(Body);
	Request->OnProcessRequestComplete().BindUObject(this, Callback);
	Request->ProcessRequest();
}

void UResponsibilitySubsystem::RequestDecisions(int32 Limit, const FString& StatusFilter, const FString& TypeFilter)
{
	if (GetCoreEndpoint().IsEmpty())
	{
		bCoreReachable = false;
		RebuildDecisionView();
		RefreshLocalStatus();
		OnDecisionsUpdated.Broadcast();
		return;
	}
	FString Path = FString::Printf(TEXT("/responsibility/decisions?limit=%d"), FMath::Clamp(Limit, 1, 200));
	if (!StatusFilter.IsEmpty())
	{
		Path += TEXT("&status=") + StatusFilter;
	}
	if (!TypeFilter.IsEmpty())
	{
		Path += TEXT("&type=") + TypeFilter;
	}
	SendGet(Path, &UResponsibilitySubsystem::OnDecisionsResponse);
}

void UResponsibilitySubsystem::RequestDecision(const FString& DecisionId)
{
	if (DecisionId.IsEmpty())
	{
		return;
	}
	if (GetCoreEndpoint().IsEmpty() || DecisionId.StartsWith(TEXT("LOCAL-")))
	{
		RebuildDecisionView();
		OnDecisionsUpdated.Broadcast();
		return;
	}
	SendGet(TEXT("/responsibility/decision?id=") + DecisionId, &UResponsibilitySubsystem::OnDecisionResponse);
}

void UResponsibilitySubsystem::RequestAudit()
{
	if (GetCoreEndpoint().IsEmpty())
	{
		bCoreReachable = false;
		CachedAudit = ComputeLocalAudit();
		RefreshLocalStatus();
		OnAuditUpdated.Broadcast(CachedAudit);
		return;
	}
	SendGet(TEXT("/responsibility/audit"), &UResponsibilitySubsystem::OnAuditResponse);
}

void UResponsibilitySubsystem::RequestErrors()
{
	if (GetCoreEndpoint().IsEmpty())
	{
		bCoreReachable = false;
		CachedErrorDecisions.Reset();
		CachedCorrections.Reset();
		for (const FResponsibilityDecision& Decision : CachedDecisions)
		{
			if (Decision.Error.bHasError)
			{
				CachedErrorDecisions.Add(Decision);
			}
			if (Decision.Correction.bHasCorrection)
			{
				CachedCorrections.Add(Decision.Correction);
			}
		}
		OnErrorsUpdated.Broadcast();
		return;
	}
	SendGet(TEXT("/responsibility/errors"), &UResponsibilitySubsystem::OnErrorsResponse);
}

void UResponsibilitySubsystem::RequestEvaluate(const FString& DecisionId)
{
	if (GetCoreEndpoint().IsEmpty() || DecisionId.StartsWith(TEXT("LOCAL-")))
	{
		const int32 Evaluated = EvaluateLocalDueDecisions();
		OnEvaluationCompleted.Broadcast(Evaluated);
		return;
	}
	TSharedPtr<FJsonObject> Payload = MakeShareable(new FJsonObject());
	if (!DecisionId.IsEmpty())
	{
		Payload->SetStringField(TEXT("id"), DecisionId);
	}
	FString Body;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
	FJsonSerializer::Serialize(Payload.ToSharedRef(), Writer);
	SendPostJson(TEXT("/responsibility/evaluate"), Body, &UResponsibilitySubsystem::OnEvaluateResponse);
}

void UResponsibilitySubsystem::RequestAll()
{
	RequestDecisions();
	RequestAudit();
	RequestErrors();
}

void UResponsibilitySubsystem::RegisterGameDecision(
	EDecisionType Type,
	const FString& Title,
	const FString& Description,
	EDecisionSource Source,
	const FString& Actor,
	const TArray<FDecisionPremise>& Premises,
	const TArray<FExpectedEffect>& ExpectedEffects,
	int32 HorizonGenerations)
{
	FResponsibilityDecision Draft;
	Draft.Type = Type;
	Draft.TypeText = DecisionTypeToCoreString(Type);
	Draft.Source = Source;
	Draft.SourceText = DecisionSourceToCoreString(Source);
	Draft.Actor = Actor.IsEmpty() ? TEXT("NEON") : Actor;
	Draft.Title = Title.IsEmpty() ? DecisionTypeDisplayName(Type) : Title;
	Draft.Description = Description;
	Draft.Premises = Premises;
	Draft.ExpectedEffects = ExpectedEffects;
	Draft.HorizonGenerations = FMath::Max(0, HorizonGenerations);
	Draft.Generation = GetCurrentGeneration();
	Draft.DueGeneration = Draft.Generation + Draft.HorizonGenerations;
	Draft.Timestamp = FDateTime::UtcNow();
	Draft.TimestampText = Draft.Timestamp.ToIso8601();
	Draft.Status = EDecisionStatus::Pending;
	Draft.StatusText = DecisionStatusToCoreString(Draft.Status);

	EnrichWithQBRAIN(Draft);
	CaptureBaseline(Draft);
	FinalizeDecisionTexts(Draft);

	if (GetCoreEndpoint().IsEmpty())
	{
		const FResponsibilityDecision Stored = AppendLocalDecision(Draft);
		OnDecisionRegistered.Broadcast(Stored);
		OnDecisionsUpdated.Broadcast();
		return;
	}
	PendingRegistrations.Add(Draft);
	SendPostJson(TEXT("/responsibility/decision"), BuildRegisterPayload(Draft),
		&UResponsibilitySubsystem::OnRegisterResponse);
}

void UResponsibilitySubsystem::RegisterSimpleDecision(
	EDecisionType Type,
	const FString& Title,
	const FString& Description,
	EDecisionSource Source,
	const FString& Actor,
	const FString& PremiseText,
	const FString& Metric,
	float ExpectedDelta,
	float Tolerance,
	int32 HorizonGenerations)
{
	TArray<FDecisionPremise> Premises;
	if (!PremiseText.IsEmpty())
	{
		FDecisionPremise Premise;
		Premise.SciClaim = PremiseText;
		Premise.Confidence = Source == EDecisionSource::AdminCommand ? 1.0f : 0.7f;
		Premise.Evidence = TEXT("Stan świata w chwili decyzji (metryki NEON-a).");
		Premises.Add(Premise);
	}
	TArray<FExpectedEffect> Effects;
	if (!Metric.IsEmpty())
	{
		FExpectedEffect Effect;
		Effect.Metric = Metric;
		Effect.ExpectedDelta = ExpectedDelta;
		Effect.Tolerance = FMath::Max(0.0f, Tolerance);
		Effect.bHasExpectedValue = false;
		Effects.Add(Effect);
	}
	RegisterGameDecision(Type, Title, Description, Source, Actor, Premises, Effects, HorizonGenerations);
}

void UResponsibilitySubsystem::OnDecisionsResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	TArray<FResponsibilityDecision> Decisions;
	if (IsCoreResponseOk(Response, bWasSuccessful)
		&& ParseDecisionsJson(Response->GetContentAsString(), Decisions))
	{
		bCoreReachable = true;
		CoreDecisions = Decisions;
		RebuildDecisionView();
		RefreshLocalStatus();
		OnDecisionsUpdated.Broadcast();
		return;
	}
	bCoreReachable = false;
	RebuildDecisionView();
	RefreshLocalStatus();
	OnDecisionsUpdated.Broadcast();
}

void UResponsibilitySubsystem::OnDecisionResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	FResponsibilityDecision Decision;
	if (IsCoreResponseOk(Response, bWasSuccessful)
		&& ParseSingleDecisionJson(Response->GetContentAsString(), Decision))
	{
		bCoreReachable = true;
		UpsertCoreDecision(Decision);
		RebuildDecisionView();
		RefreshLocalStatus();
		OnDecisionsUpdated.Broadcast();
		return;
	}
	bCoreReachable = false;
	RebuildDecisionView();
	OnDecisionsUpdated.Broadcast();
}

void UResponsibilitySubsystem::OnRegisterResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	FResponsibilityDecision Draft;
	bool bHasDraft = false;
	if (!PendingRegistrations.IsEmpty())
	{
		Draft = PendingRegistrations[0];
		PendingRegistrations.RemoveAt(0);
		bHasDraft = true;
	}

	FResponsibilityDecision Decision;
	if (IsCoreResponseOk(Response, bWasSuccessful)
		&& ParseSingleDecisionJson(Response->GetContentAsString(), Decision))
	{
		bCoreReachable = true;
		UpsertCoreDecision(Decision);
		RebuildDecisionView();
		RefreshLocalStatus();
		OnDecisionRegistered.Broadcast(Decision);
		OnDecisionsUpdated.Broadcast();
		return;
	}

	// Rdzeń niedostępny: decyzja nie ginie — trafia do księgi lokalnej.
	bCoreReachable = false;
	if (bHasDraft)
	{
		const FResponsibilityDecision Stored = AppendLocalDecision(Draft);
		OnDecisionRegistered.Broadcast(Stored);
	}
	RebuildDecisionView();
	RefreshLocalStatus();
	OnDecisionsUpdated.Broadcast();
}

void UResponsibilitySubsystem::OnEvaluateResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	TArray<FResponsibilityDecision> Evaluated;
	if (IsCoreResponseOk(Response, bWasSuccessful)
		&& ParseEvaluateJson(Response->GetContentAsString(), Evaluated))
	{
		bCoreReachable = true;
		for (const FResponsibilityDecision& Decision : Evaluated)
		{
			UpsertCoreDecision(Decision);
		}
		RebuildDecisionView();
		RefreshLocalStatus();
		// Lokalne wpisy offline ewaluujemy lokalnie także przy rdzeniu.
		const int32 LocalEvaluated = EvaluateLocalDueDecisions();
		OnEvaluationCompleted.Broadcast(Evaluated.Num() + LocalEvaluated);
		OnDecisionsUpdated.Broadcast();
		// Po ewaluacji odśwież audyt i błędy — liczby w panelu admina.
		RequestAudit();
		RequestErrors();
		return;
	}
	bCoreReachable = false;
	const int32 LocalEvaluated = EvaluateLocalDueDecisions();
	OnEvaluationCompleted.Broadcast(LocalEvaluated);
}

void UResponsibilitySubsystem::OnErrorsResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	TArray<FResponsibilityDecision> ErrorDecisions;
	TArray<FDecisionCorrection> Corrections;
	if (IsCoreResponseOk(Response, bWasSuccessful)
		&& ParseErrorsJson(Response->GetContentAsString(), ErrorDecisions, Corrections))
	{
		bCoreReachable = true;
		CachedErrorDecisions = ErrorDecisions;
		CachedCorrections = Corrections;
		for (const FResponsibilityDecision& Decision : ErrorDecisions)
		{
			// Obiekt błędu bywa częściowy: nie nadpisuj pełnego wpisu
			// księgi — zaktualizuj tylko błąd, korektę i status.
			FResponsibilityDecision Existing;
			if (GetDecisionById(Decision.Id, Existing)
				&& Decision.ExpectedEffects.IsEmpty() && Decision.Premises.IsEmpty())
			{
				Existing.Error = Decision.Error;
				if (Decision.Correction.bHasCorrection)
				{
					Existing.Correction = Decision.Correction;
				}
				if (Existing.Status == EDecisionStatus::Pending)
				{
					Existing.Status = EDecisionStatus::ErrorDetected;
					Existing.StatusText = DecisionStatusToCoreString(Existing.Status);
				}
				FinalizeDecisionTexts(Existing);
				UpsertCoreDecision(Existing);
			}
			else
			{
				UpsertCoreDecision(Decision);
			}
		}
		RebuildDecisionView();
		OnErrorsUpdated.Broadcast();
		return;
	}
	bCoreReachable = false;
	CachedErrorDecisions.Reset();
	CachedCorrections.Reset();
	for (const FResponsibilityDecision& Decision : CachedDecisions)
	{
		if (Decision.Error.bHasError)
		{
			CachedErrorDecisions.Add(Decision);
		}
		if (Decision.Correction.bHasCorrection)
		{
			CachedCorrections.Add(Decision.Correction);
		}
	}
	OnErrorsUpdated.Broadcast();
}

void UResponsibilitySubsystem::OnAuditResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	FResponsibilityAudit Audit;
	if (IsCoreResponseOk(Response, bWasSuccessful)
		&& ParseAuditJson(Response->GetContentAsString(), Audit))
	{
		bCoreReachable = true;
		CachedAudit = Audit;
		RefreshLocalStatus();
		OnAuditUpdated.Broadcast(CachedAudit);
		return;
	}
	bCoreReachable = false;
	CachedAudit = ComputeLocalAudit();
	RefreshLocalStatus();
	OnAuditUpdated.Broadcast(CachedAudit);
}

bool UResponsibilitySubsystem::GetDecisionById(const FString& DecisionId, FResponsibilityDecision& OutDecision) const
{
	for (const FResponsibilityDecision& Decision : CachedDecisions)
	{
		if (Decision.Id == DecisionId)
		{
			OutDecision = Decision;
			return true;
		}
	}
	for (const FResponsibilityDecision& Decision : LocalLedger)
	{
		if (Decision.Id == DecisionId)
		{
			OutDecision = Decision;
			return true;
		}
	}
	return false;
}

TArray<FResponsibilityDecision> UResponsibilitySubsystem::GetPendingDueDecisions() const
{
	const int32 Generation = GetCurrentGeneration();
	TArray<FResponsibilityDecision> Due;
	for (const FResponsibilityDecision& Decision : CachedDecisions)
	{
		if (Decision.Status == EDecisionStatus::Pending && Decision.DueGeneration <= Generation)
		{
			Due.Add(Decision);
		}
	}
	return Due;
}

bool UResponsibilitySubsystem::ParseDecisionsJson(const FString& Json, TArray<FResponsibilityDecision>& OutDecisions) const
{
	TSharedPtr<FJsonObject> Root;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return false;
	}
	const TArray<TSharedPtr<FJsonValue>>* Decisions = nullptr;
	if (!Root->TryGetArrayField(TEXT("decisions"), Decisions))
	{
		return false;
	}
	OutDecisions.Reset();
	for (const TSharedPtr<FJsonValue>& Value : *Decisions)
	{
		const TSharedPtr<FJsonObject>* Object = nullptr;
		if (!Value->TryGetObject(Object) || !Object)
		{
			continue;
		}
		FResponsibilityDecision Decision;
		if (ParseDecisionObject(*Object, Decision))
		{
			OutDecisions.Add(Decision);
		}
	}
	return true;
}

bool UResponsibilitySubsystem::ParseSingleDecisionJson(const FString& Json, FResponsibilityDecision& OutDecision) const
{
	TSharedPtr<FJsonObject> Root;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return false;
	}
	const TSharedPtr<FJsonObject>* DecisionObject = nullptr;
	if (Root->TryGetObjectField(TEXT("decision"), DecisionObject) && DecisionObject)
	{
		return ParseDecisionObject(*DecisionObject, OutDecision);
	}
	// Odpowiedź bez otoczki: sam obiekt decyzji.
	return ParseDecisionObject(Root, OutDecision);
}

bool UResponsibilitySubsystem::ParseEvaluateJson(const FString& Json, TArray<FResponsibilityDecision>& OutEvaluated) const
{
	TSharedPtr<FJsonObject> Root;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return false;
	}
	OutEvaluated.Reset();
	const TArray<TSharedPtr<FJsonValue>>* Evaluated = nullptr;
	if (Root->TryGetArrayField(TEXT("evaluated"), Evaluated))
	{
		for (const TSharedPtr<FJsonValue>& Value : *Evaluated)
		{
			const TSharedPtr<FJsonObject>* Object = nullptr;
			if (!Value->TryGetObject(Object) || !Object)
			{
				continue;
			}
			FResponsibilityDecision Decision;
			if (ParseDecisionObject(*Object, Decision))
			{
				OutEvaluated.Add(Decision);
			}
		}
		return true;
	}
	// Ewaluacja jednej decyzji może wrócić jako pojedynczy wpis.
	FResponsibilityDecision Single;
	if (ParseSingleDecisionJson(Json, Single) && !Single.Id.IsEmpty())
	{
		OutEvaluated.Add(Single);
		return true;
	}
	return false;
}

bool UResponsibilitySubsystem::ParseErrorsJson(const FString& Json, TArray<FResponsibilityDecision>& OutErrorDecisions, TArray<FDecisionCorrection>& OutCorrections) const
{
	TSharedPtr<FJsonObject> Root;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return false;
	}
	OutErrorDecisions.Reset();
	OutCorrections.Reset();

	const TArray<TSharedPtr<FJsonValue>>* Errors = nullptr;
	if (Root->TryGetArrayField(TEXT("errors"), Errors))
	{
		for (const TSharedPtr<FJsonValue>& Value : *Errors)
		{
			const TSharedPtr<FJsonObject>* Object = nullptr;
			if (!Value->TryGetObject(Object) || !Object)
			{
				continue;
			}
			// Wpis błędu bywa pełną decyzją albo samym obiektem błędu.
			FResponsibilityDecision Decision;
			if (ParseDecisionObject(*Object, Decision) && !Decision.Id.IsEmpty())
			{
				if (!Decision.Error.bHasError)
				{
					Decision.Error = ParseErrorObject(*Object);
				}
				OutErrorDecisions.Add(Decision);
			}
			else
			{
				FResponsibilityDecision ErrorOnly;
				ErrorOnly.Id = GetStringFieldAny(*Object, { TEXT("decision_id"), TEXT("id") });
				ErrorOnly.Title = GetStringFieldAny(*Object, { TEXT("title"), TEXT("decision_title") });
				ErrorOnly.Status = EDecisionStatus::ErrorDetected;
				ErrorOnly.StatusText = DecisionStatusToCoreString(ErrorOnly.Status);
				ErrorOnly.Error = ParseErrorObject(*Object);
				ErrorOnly.bFromCore = true;
				FinalizeDecisionTexts(ErrorOnly);
				OutErrorDecisions.Add(ErrorOnly);
			}
		}
	}

	const TArray<TSharedPtr<FJsonValue>>* Corrections = nullptr;
	if (Root->TryGetArrayField(TEXT("corrections"), Corrections))
	{
		for (const TSharedPtr<FJsonValue>& Value : *Corrections)
		{
			const TSharedPtr<FJsonObject>* Object = nullptr;
			if (!Value->TryGetObject(Object) || !Object)
			{
				continue;
			}
			OutCorrections.Add(ParseCorrectionObject(*Object));
		}
	}
	return true;
}

bool UResponsibilitySubsystem::ParseAuditJson(const FString& Json, FResponsibilityAudit& OutAudit) const
{
	TSharedPtr<FJsonObject> Root;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return false;
	}
	const TSharedPtr<FJsonObject>* AuditObject = nullptr;
	if (!Root->TryGetObjectField(TEXT("audit"), AuditObject) || !AuditObject)
	{
		return false;
	}
	const TSharedPtr<FJsonObject>& Audit = *AuditObject;
	OutAudit = FResponsibilityAudit();
	OutAudit.bAvailable = true;
	OutAudit.bFromCore = true;
	OutAudit.TotalDecisions = JsonInt(Audit, TEXT("total_decisions"));
	OutAudit.EvaluatedCount = JsonInt(Audit, TEXT("evaluated"));
	OutAudit.PendingCount = JsonInt(Audit, TEXT("pending"), FMath::Max(0, OutAudit.TotalDecisions - OutAudit.EvaluatedCount));

	auto ParseCountMap = [](const TSharedPtr<FJsonObject>& Parent, const TCHAR* Field, TMap<FString, int32>& OutMap)
	{
		const TSharedPtr<FJsonObject>* MapObject = nullptr;
		if (!Parent->TryGetObjectField(Field, MapObject) || !MapObject)
		{
			return;
		}
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*MapObject)->Values)
		{
			double Count = 0.0;
			if (Pair.Value.IsValid() && Pair.Value->TryGetNumber(Count))
			{
				OutMap.Add(Pair.Key, static_cast<int32>(Count));
			}
		}
	};
	ParseCountMap(Audit, TEXT("by_type"), OutAudit.ByType);
	ParseCountMap(Audit, TEXT("by_source"), OutAudit.BySource);
	ParseCountMap(Audit, TEXT("errors_by_class"), OutAudit.ErrorsByClass);
	for (const TPair<FString, int32>& Pair : OutAudit.ErrorsByClass)
	{
		OutAudit.ErrorCount += Pair.Value;
	}

	const TSharedPtr<FJsonObject>* Accuracy = nullptr;
	if (Audit->TryGetObjectField(TEXT("projection_accuracy"), Accuracy) && Accuracy)
	{
		OutAudit.ProjectionMeanAbsError = JsonFloat(*Accuracy, TEXT("mean_abs_error"));
		OutAudit.ProjectionSamples = JsonInt(*Accuracy, TEXT("samples"));
	}
	const TSharedPtr<FJsonObject>* Chain = nullptr;
	if (Audit->TryGetObjectField(TEXT("chain_integrity"), Chain) && Chain)
	{
		bool bValid = true;
		(*Chain)->TryGetBoolField(TEXT("valid"), bValid);
		OutAudit.bChainValid = bValid;
		OutAudit.ChainEntries = JsonInt(*Chain, TEXT("entries"), OutAudit.TotalDecisions);
	}

	const TArray<TSharedPtr<FJsonValue>>* Serious = nullptr;
	if (Audit->TryGetArrayField(TEXT("serious_errors"), Serious))
	{
		for (const TSharedPtr<FJsonValue>& Value : *Serious)
		{
			FString Text;
			if (Value->TryGetString(Text))
			{
				OutAudit.SeriousErrorsText.Add(Text);
				OutAudit.SeriousErrorIds.Add(Text);
				continue;
			}
			const TSharedPtr<FJsonObject>* Object = nullptr;
			if (Value->TryGetObject(Object) && Object)
			{
				const FString Id = GetStringFieldAny(*Object, { TEXT("decision_id"), TEXT("id") });
				const FString Description = GetStringFieldAny(*Object, { TEXT("description"), TEXT("title"), TEXT("error") });
				if (!Id.IsEmpty())
				{
					OutAudit.SeriousErrorIds.Add(Id);
				}
				OutAudit.SeriousErrorsText.Add(FString::Printf(TEXT("%s — %s"), *Id, *Description));
			}
		}
	}
	const TArray<TSharedPtr<FJsonValue>>* PendingDue = nullptr;
	if (Audit->TryGetArrayField(TEXT("pending_due"), PendingDue))
	{
		for (const TSharedPtr<FJsonValue>& Value : *PendingDue)
		{
			FString Text;
			if (Value->TryGetString(Text))
			{
				OutAudit.PendingDueIds.Add(Text);
				continue;
			}
			const TSharedPtr<FJsonObject>* Object = nullptr;
			if (Value->TryGetObject(Object) && Object)
			{
				const FString Id = GetStringFieldAny(*Object, { TEXT("decision_id"), TEXT("id") });
				if (!Id.IsEmpty())
				{
					OutAudit.PendingDueIds.Add(Id);
				}
			}
		}
	}
	OutAudit.SummaryText = FString::Printf(
		TEXT("Księga NEON-a (rdzeń): %d decyzji, %d ewaluowanych, %d błędów. Trafność projekcji: średni błąd %.3f (próbek %d). Łańcuch hashy: %s (%d wpisów). Należne do ewaluacji: %d."),
		OutAudit.TotalDecisions, OutAudit.EvaluatedCount, OutAudit.ErrorCount,
		OutAudit.ProjectionMeanAbsError, OutAudit.ProjectionSamples,
		OutAudit.bChainValid ? TEXT("nienaruszony") : TEXT("USZKODZONY"),
		OutAudit.ChainEntries, OutAudit.PendingDueIds.Num());
	return true;
}

bool UResponsibilitySubsystem::ParseDecisionObject(const TSharedPtr<FJsonObject>& Object, FResponsibilityDecision& OutDecision)
{
	if (!Object.IsValid())
	{
		return false;
	}
	OutDecision = FResponsibilityDecision();
	OutDecision.bFromCore = true;
	OutDecision.Id = GetStringFieldAny(Object, { TEXT("id"), TEXT("decision_id") });
	OutDecision.Seq = JsonInt(Object, TEXT("seq"));
	OutDecision.TimestampText = GetStringFieldAny(Object, { TEXT("timestamp"), TEXT("time"), TEXT("created_at") });
	OutDecision.Timestamp = ParseDateTime(OutDecision.TimestampText);
	OutDecision.Generation = JsonInt(Object, TEXT("generation"));
	OutDecision.TypeText = GetStringFieldAny(Object, { TEXT("type"), TEXT("decision_type") });
	OutDecision.Type = DecisionTypeFromString(OutDecision.TypeText);
	if (OutDecision.TypeText.IsEmpty())
	{
		OutDecision.TypeText = DecisionTypeToCoreString(OutDecision.Type);
	}
	OutDecision.SourceText = GetStringFieldAny(Object, { TEXT("source") });
	OutDecision.Source = DecisionSourceFromString(OutDecision.SourceText);
	if (OutDecision.SourceText.IsEmpty())
	{
		OutDecision.SourceText = DecisionSourceToCoreString(OutDecision.Source);
	}
	OutDecision.Actor = GetStringFieldAny(Object, { TEXT("actor"), TEXT("decided_by") });
	OutDecision.Title = GetStringFieldAny(Object, { TEXT("title"), TEXT("name") });
	OutDecision.Description = GetStringFieldAny(Object, { TEXT("description"), TEXT("summary") });
	OutDecision.HorizonGenerations = JsonInt(Object, TEXT("horizon_generations"), 1);
	OutDecision.DueGeneration = JsonInt(Object, TEXT("due_generation"), OutDecision.Generation + OutDecision.HorizonGenerations);
	OutDecision.StatusText = GetStringFieldAny(Object, { TEXT("status") });
	OutDecision.Status = DecisionStatusFromString(OutDecision.StatusText);
	if (OutDecision.StatusText.IsEmpty())
	{
		OutDecision.StatusText = DecisionStatusToCoreString(OutDecision.Status);
	}
	OutDecision.PrevHash = GetStringFieldAny(Object, { TEXT("prev_hash"), TEXT("previous_hash") });
	OutDecision.EntryHash = GetStringFieldAny(Object, { TEXT("entry_hash"), TEXT("hash") });

	const TSharedPtr<FJsonObject>* Premises = nullptr;
	if (Object->TryGetObjectField(TEXT("premises"), Premises) && Premises)
	{
		ParsePremisesObject(*Premises, OutDecision);
	}

	const TArray<TSharedPtr<FJsonValue>>* Expected = nullptr;
	if (Object->TryGetArrayField(TEXT("expected_effects"), Expected))
	{
		for (const TSharedPtr<FJsonValue>& Value : *Expected)
		{
			const TSharedPtr<FJsonObject>* EffectObject = nullptr;
			if (Value->TryGetObject(EffectObject) && EffectObject)
			{
				OutDecision.ExpectedEffects.Add(ParseExpectedEffectObject(*EffectObject));
			}
		}
	}

	const TSharedPtr<FJsonObject>* Baseline = nullptr;
	if (Object->TryGetObjectField(TEXT("baseline"), Baseline) && Baseline)
	{
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*Baseline)->Values)
		{
			double Value = 0.0;
			if (Pair.Value.IsValid() && Pair.Value->TryGetNumber(Value))
			{
				OutDecision.Baseline.Add(Pair.Key, static_cast<float>(Value));
			}
		}
	}

	const TArray<TSharedPtr<FJsonValue>>* Actual = nullptr;
	if (Object->TryGetArrayField(TEXT("actual_effects"), Actual))
	{
		for (const TSharedPtr<FJsonValue>& Value : *Actual)
		{
			const TSharedPtr<FJsonObject>* EffectObject = nullptr;
			if (Value->TryGetObject(EffectObject) && EffectObject)
			{
				OutDecision.ActualEffects.Add(ParseActualEffectObject(*EffectObject));
			}
		}
	}

	FString EvaluationText;
	if (Object->TryGetStringField(TEXT("evaluation"), EvaluationText))
	{
		OutDecision.Evaluation.bEvaluated = OutDecision.Status != EDecisionStatus::Pending;
		OutDecision.Evaluation.Details = EvaluationText;
		OutDecision.Evaluation.Verdict = EvaluationText;
	}
	const TSharedPtr<FJsonObject>* Evaluation = nullptr;
	if (Object->TryGetObjectField(TEXT("evaluation"), Evaluation) && Evaluation)
	{
		OutDecision.Evaluation.bEvaluated = true;
		OutDecision.Evaluation.MeanAbsError = JsonFloat(*Evaluation, TEXT("mean_abs_error"));
		OutDecision.Evaluation.Verdict = GetStringFieldAny(*Evaluation, { TEXT("verdict"), TEXT("summary"), TEXT("result") });
		OutDecision.Evaluation.Details = GetStringFieldAny(*Evaluation, { TEXT("details"), TEXT("description"), TEXT("summary") });
		OutDecision.Evaluation.EvaluatedAtText = GetStringFieldAny(*Evaluation, { TEXT("evaluated_at"), TEXT("timestamp") });
		bool bEvaluatedFlag = true;
		if ((*Evaluation)->TryGetBoolField(TEXT("evaluated"), bEvaluatedFlag))
		{
			OutDecision.Evaluation.bEvaluated = bEvaluatedFlag;
		}
	}

	const TSharedPtr<FJsonObject>* Error = nullptr;
	if (Object->TryGetObjectField(TEXT("error"), Error) && Error)
	{
		OutDecision.Error = ParseErrorObject(*Error);
	}
	const TSharedPtr<FJsonObject>* Correction = nullptr;
	if (Object->TryGetObjectField(TEXT("correction"), Correction) && Correction)
	{
		OutDecision.Correction = ParseCorrectionObject(*Correction);
		if (OutDecision.Correction.DecisionId.IsEmpty())
		{
			OutDecision.Correction.DecisionId = OutDecision.Id;
		}
	}
	FString CorrectionText;
	if (Object->TryGetStringField(TEXT("correction"), CorrectionText) && !CorrectionText.IsEmpty())
	{
		OutDecision.Correction.bHasCorrection = true;
		OutDecision.Correction.DecisionId = OutDecision.Id;
		OutDecision.Correction.Description = CorrectionText;
	}

	FinalizeDecisionTexts(OutDecision);
	return !OutDecision.Id.IsEmpty() || !OutDecision.Title.IsEmpty();
}

void UResponsibilitySubsystem::ParsePremisesObject(const TSharedPtr<FJsonObject>& Object, FResponsibilityDecision& OutDecision)
{
	if (!Object.IsValid())
	{
		return;
	}
	const TArray<TSharedPtr<FJsonValue>>* Claims = nullptr;
	if (Object->TryGetArrayField(TEXT("sci_claims"), Claims))
	{
		for (const TSharedPtr<FJsonValue>& Value : *Claims)
		{
			OutDecision.Premises.Add(ParsePremiseValue(Value));
		}
	}
	const TSharedPtr<FJsonObject>* Projection = nullptr;
	if (Object->TryGetObjectField(TEXT("qbrain_projection"), Projection) && Projection)
	{
		OutDecision.QBRAINProjectionText = JsonObjectToString(*Projection);
		OutDecision.QBRAINVariantText = GetStringFieldAny(*Projection, { TEXT("variant"), TEXT("recommended_variant"), TEXT("variant_name") });
		OutDecision.QBRAINReason = GetStringFieldAny(*Projection, { TEXT("decision_reason"), TEXT("reason"), TEXT("summary") });
		OutDecision.QBRAINDecisionScore = JsonFloat(*Projection, TEXT("decision_score"));
		OutDecision.QBRAINMaxRisk = JsonFloat(*Projection, TEXT("max_risk"));
		OutDecision.QBRAINMinFitness = JsonFloat(*Projection, TEXT("min_fitness"));
	}
	const TArray<TSharedPtr<FJsonValue>>* Refs = nullptr;
	if (Object->TryGetArrayField(TEXT("data_refs"), Refs))
	{
		for (const TSharedPtr<FJsonValue>& Value : *Refs)
		{
			FString Text;
			if (Value->TryGetString(Text))
			{
				OutDecision.DataRefs.Add(Text);
				continue;
			}
			const TSharedPtr<FJsonObject>* RefObject = nullptr;
			if (Value->TryGetObject(RefObject) && RefObject)
			{
				OutDecision.DataRefs.Add(GetStringFieldAny(*RefObject, { TEXT("ref"), TEXT("id"), TEXT("name"), TEXT("label") }));
			}
		}
	}
}

FDecisionPremise UResponsibilitySubsystem::ParsePremiseValue(const TSharedPtr<FJsonValue>& Value)
{
	FDecisionPremise Premise;
	if (!Value.IsValid())
	{
		return Premise;
	}
	FString Text;
	if (Value->TryGetString(Text))
	{
		Premise.SciClaim = Text;
		Premise.Confidence = 0.5f;
		return Premise;
	}
	const TSharedPtr<FJsonObject>* Object = nullptr;
	if (Value->TryGetObject(Object) && Object)
	{
		Premise.SciClaim = GetStringFieldAny(*Object, { TEXT("claim"), TEXT("text"), TEXT("sci_claim"), TEXT("statement") });
		Premise.ClaimId = GetStringFieldAny(*Object, { TEXT("claim_id"), TEXT("id") });
		Premise.Confidence = FMath::Clamp(JsonFloat(*Object, TEXT("confidence"), 0.5f), 0.0f, 1.0f);
		Premise.Evidence = GetStringFieldAny(*Object, { TEXT("evidence"), TEXT("justification") });
		const TArray<TSharedPtr<FJsonValue>>* EvidenceArray = nullptr;
		if (Premise.Evidence.IsEmpty() && (*Object)->TryGetArrayField(TEXT("evidence"), EvidenceArray))
		{
			TArray<FString> Parts;
			for (const TSharedPtr<FJsonValue>& Item : *EvidenceArray)
			{
				Parts.Add(Item->AsString());
			}
			Premise.Evidence = FString::Join(Parts, TEXT("; "));
		}
	}
	return Premise;
}

FExpectedEffect UResponsibilitySubsystem::ParseExpectedEffectObject(const TSharedPtr<FJsonObject>& Object)
{
	FExpectedEffect Effect;
	if (!Object.IsValid())
	{
		return Effect;
	}
	Effect.Metric = GetStringFieldAny(Object, { TEXT("metric"), TEXT("name") });
	double Number = 0.0;
	if (GetNumberFieldAny(Object, { TEXT("expected_delta"), TEXT("delta") }, Number))
	{
		Effect.ExpectedDelta = static_cast<float>(Number);
	}
	if (GetNumberFieldAny(Object, { TEXT("expected_value"), TEXT("value") }, Number))
	{
		Effect.ExpectedValue = static_cast<float>(Number);
		Effect.bHasExpectedValue = true;
	}
	if (GetNumberFieldAny(Object, { TEXT("tolerance") }, Number))
	{
		Effect.Tolerance = FMath::Max(0.0f, static_cast<float>(Number));
	}
	return Effect;
}

FActualEffect UResponsibilitySubsystem::ParseActualEffectObject(const TSharedPtr<FJsonObject>& Object)
{
	FActualEffect Effect;
	if (!Object.IsValid())
	{
		return Effect;
	}
	Effect.Metric = GetStringFieldAny(Object, { TEXT("metric"), TEXT("name") });
	double Number = 0.0;
	if (GetNumberFieldAny(Object, { TEXT("actual_delta"), TEXT("delta") }, Number))
	{
		Effect.ActualDelta = static_cast<float>(Number);
	}
	if (GetNumberFieldAny(Object, { TEXT("actual_value"), TEXT("value") }, Number))
	{
		Effect.ActualValue = static_cast<float>(Number);
	}
	if (GetNumberFieldAny(Object, { TEXT("abs_error"), TEXT("error") }, Number))
	{
		Effect.AbsError = FMath::Abs(static_cast<float>(Number));
	}
	bool bWithin = false;
	if (Object->TryGetBoolField(TEXT("within_tolerance"), bWithin))
	{
		Effect.bWithinTolerance = bWithin;
	}
	return Effect;
}

FDecisionError UResponsibilitySubsystem::ParseErrorObject(const TSharedPtr<FJsonObject>& Object)
{
	FDecisionError Error;
	if (!Object.IsValid())
	{
		return Error;
	}
	const FString ClassText = GetStringFieldAny(Object, { TEXT("class"), TEXT("error_class"), TEXT("type") });
	Error.ErrorClass = DecisionErrorClassFromString(ClassText);
	Error.Description = GetStringFieldAny(Object, { TEXT("description"), TEXT("details"), TEXT("message") });
	double SeverityNumber = 0.0;
	FString SeverityText;
	if (Object->TryGetStringField(TEXT("severity"), SeverityText))
	{
		Error.Severity = SeverityText;
		const FString Key = NormalizeResponsibilityKey(SeverityText);
		Error.SeverityScore = Key == TEXT("critical") || Key == TEXT("krytyczna") ? 1.0f
			: (Key == TEXT("high") || Key == TEXT("wysoka") ? 0.8f
			: (Key == TEXT("medium") || Key == TEXT("srednia") ? 0.5f : 0.25f));
	}
	else if (Object->TryGetNumberField(TEXT("severity"), SeverityNumber))
	{
		Error.SeverityScore = FMath::Clamp(static_cast<float>(SeverityNumber), 0.0f, 1.0f);
		Error.Severity = Error.SeverityScore >= 0.9f ? TEXT("krytyczna")
			: (Error.SeverityScore >= 0.75f ? TEXT("wysoka")
			: (Error.SeverityScore >= 0.45f ? TEXT("średnia") : TEXT("niska")));
	}
	if (GetNumberFieldAny(Object, { TEXT("severity_score") }, SeverityNumber))
	{
		Error.SeverityScore = FMath::Clamp(static_cast<float>(SeverityNumber), 0.0f, 1.0f);
	}
	Error.bHasError = Error.ErrorClass != EDecisionErrorClass::None || !Error.Description.IsEmpty();
	if (Error.bHasError && Error.Severity.IsEmpty())
	{
		Error.Severity = TEXT("średnia");
		Error.SeverityScore = FMath::Max(Error.SeverityScore, 0.5f);
	}
	return Error;
}

FDecisionCorrection UResponsibilitySubsystem::ParseCorrectionObject(const TSharedPtr<FJsonObject>& Object)
{
	FDecisionCorrection Correction;
	if (!Object.IsValid())
	{
		return Correction;
	}
	Correction.CorrectionId = GetStringFieldAny(Object, { TEXT("correction_id"), TEXT("id") });
	Correction.DecisionId = GetStringFieldAny(Object, { TEXT("decision_id") });
	Correction.Description = GetStringFieldAny(Object, { TEXT("description"), TEXT("summary"), TEXT("text") });
	Correction.Action = GetStringFieldAny(Object, { TEXT("action"), TEXT("corrective_action") });
	Correction.TimestampText = GetStringFieldAny(Object, { TEXT("timestamp"), TEXT("created_at") });
	Correction.Timestamp = ParseDateTime(Correction.TimestampText);
	Correction.bHasCorrection = !Correction.Description.IsEmpty() || !Correction.Action.IsEmpty()
		|| !Correction.CorrectionId.IsEmpty();
	return Correction;
}

FString UResponsibilitySubsystem::JsonObjectToString(const TSharedPtr<FJsonObject>& Object)
{
	if (!Object.IsValid())
	{
		return FString();
	}
	FString Text;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Text);
	FJsonSerializer::Serialize(Object.ToSharedRef(), Writer);
	return Text;
}

FString UResponsibilitySubsystem::GetStringFieldAny(const TSharedPtr<FJsonObject>& Object, const TArray<FString>& FieldNames)
{
	if (!Object.IsValid())
	{
		return FString();
	}
	for (const FString& Field : FieldNames)
	{
		FString Value;
		if (Object->TryGetStringField(Field, Value) && !Value.IsEmpty())
		{
			return Value;
		}
	}
	return FString();
}

bool UResponsibilitySubsystem::GetNumberFieldAny(const TSharedPtr<FJsonObject>& Object, const TArray<FString>& FieldNames, double& OutValue)
{
	if (!Object.IsValid())
	{
		return false;
	}
	for (const FString& Field : FieldNames)
	{
		if (Object->TryGetNumberField(Field, OutValue))
		{
			return true;
		}
	}
	return false;
}

FDateTime UResponsibilitySubsystem::ParseDateTime(const FString& Text)
{
	FDateTime Result;
	if (!Text.IsEmpty() && FDateTime::ParseIso8601(*Text, Result))
	{
		return Result;
	}
	if (!Text.IsEmpty() && FDateTime::Parse(*Text, Result))
	{
		return Result;
	}
	return FDateTime::UtcNow();
}

FString UResponsibilitySubsystem::BuildPremisesText(const FResponsibilityDecision& Decision)
{
	FString Text;
	for (const FDecisionPremise& Premise : Decision.Premises)
	{
		Text += FString::Printf(TEXT("• SCI (pewność %.2f): %s"), Premise.Confidence, *Premise.SciClaim);
		if (!Premise.Evidence.IsEmpty())
		{
			Text += FString::Printf(TEXT(" Dowód: %s"), *Premise.Evidence);
		}
		Text += TEXT("\n");
	}
	if (!Decision.QBRAINReason.IsEmpty() || !Decision.QBRAINVariantText.IsEmpty())
	{
		Text += FString::Printf(TEXT("• Q-BRAIN 4D: wariant %s, wynik %.2f, ryzyko maks. %.2f, min fitness %.2f. %s\n"),
			Decision.QBRAINVariantText.IsEmpty() ? TEXT("—") : *Decision.QBRAINVariantText,
			Decision.QBRAINDecisionScore, Decision.QBRAINMaxRisk, Decision.QBRAINMinFitness,
			*Decision.QBRAINReason);
	}
	else if (!Decision.QBRAINProjectionText.IsEmpty())
	{
		Text += TEXT("• Q-BRAIN 4D: ") + Decision.QBRAINProjectionText + TEXT("\n");
	}
	if (!Decision.DataRefs.IsEmpty())
	{
		Text += TEXT("• Dane: ") + FString::Join(Decision.DataRefs, TEXT(", ")) + TEXT("\n");
	}
	return Text.TrimEnd();
}

FString UResponsibilitySubsystem::BuildBaselineText(const TMap<FString, float>& Baseline)
{
	TArray<FString> Parts;
	for (const TPair<FString, float>& Pair : Baseline)
	{
		Parts.Add(FString::Printf(TEXT("%s=%.3f"), *Pair.Key, Pair.Value));
	}
	Parts.Sort();
	return FString::Join(Parts, TEXT(", "));
}

void UResponsibilitySubsystem::FinalizeDecisionTexts(FResponsibilityDecision& Decision)
{
	if (Decision.TypeText.IsEmpty())
	{
		Decision.TypeText = DecisionTypeToCoreString(Decision.Type);
	}
	if (Decision.SourceText.IsEmpty())
	{
		Decision.SourceText = DecisionSourceToCoreString(Decision.Source);
	}
	if (Decision.StatusText.IsEmpty())
	{
		Decision.StatusText = DecisionStatusToCoreString(Decision.Status);
	}
	Decision.PremisesText = BuildPremisesText(Decision);
	Decision.BaselineText = BuildBaselineText(Decision.Baseline);
	if (Decision.TimestampText.IsEmpty() && Decision.Timestamp.GetTicks() > 0)
	{
		Decision.TimestampText = Decision.Timestamp.ToIso8601();
	}
}

FString UResponsibilitySubsystem::BuildRegisterPayload(const FResponsibilityDecision& Draft) const
{
	TSharedPtr<FJsonObject> Payload = MakeShareable(new FJsonObject());
	Payload->SetStringField(TEXT("type"), DecisionTypeToCoreString(Draft.Type));
	Payload->SetStringField(TEXT("title"), Draft.Title);
	Payload->SetStringField(TEXT("description"), Draft.Description);
	Payload->SetStringField(TEXT("source"), DecisionSourceToCoreString(Draft.Source));
	Payload->SetStringField(TEXT("actor"), Draft.Actor);
	Payload->SetNumberField(TEXT("horizon_generations"), Draft.HorizonGenerations);

	TSharedPtr<FJsonObject> Premises = MakeShareable(new FJsonObject());
	TArray<TSharedPtr<FJsonValue>> Claims;
	for (const FDecisionPremise& Premise : Draft.Premises)
	{
		TSharedPtr<FJsonObject> Claim = MakeShareable(new FJsonObject());
		Claim->SetStringField(TEXT("claim"), Premise.SciClaim);
		Claim->SetNumberField(TEXT("confidence"), Premise.Confidence);
		Claim->SetStringField(TEXT("evidence"), Premise.Evidence);
		if (!Premise.ClaimId.IsEmpty())
		{
			Claim->SetStringField(TEXT("claim_id"), Premise.ClaimId);
		}
		Claims.Add(MakeShareable(new FJsonValueObject(Claim)));
	}
	Premises->SetArrayField(TEXT("sci_claims"), Claims);

	TSharedPtr<FJsonObject> Projection = MakeShareable(new FJsonObject());
	if (!Draft.QBRAINProjectionText.IsEmpty())
	{
		TSharedPtr<FJsonObject> Parsed;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Draft.QBRAINProjectionText);
		if (FJsonSerializer::Deserialize(Reader, Parsed) && Parsed.IsValid())
		{
			Projection = Parsed;
		}
	}
	if (!Draft.QBRAINVariantText.IsEmpty())
	{
		Projection->SetStringField(TEXT("variant"), Draft.QBRAINVariantText);
	}
	if (!Draft.QBRAINReason.IsEmpty())
	{
		Projection->SetStringField(TEXT("decision_reason"), Draft.QBRAINReason);
	}
	Projection->SetNumberField(TEXT("decision_score"), Draft.QBRAINDecisionScore);
	Projection->SetNumberField(TEXT("max_risk"), Draft.QBRAINMaxRisk);
	Projection->SetNumberField(TEXT("min_fitness"), Draft.QBRAINMinFitness);
	Projection->SetNumberField(TEXT("horizon_generations"), Draft.HorizonGenerations);
	Premises->SetObjectField(TEXT("qbrain_projection"), Projection);

	TArray<TSharedPtr<FJsonValue>> Refs;
	for (const FString& Ref : Draft.DataRefs)
	{
		Refs.Add(MakeShareable(new FJsonValueString(Ref)));
	}
	Premises->SetArrayField(TEXT("data_refs"), Refs);
	Payload->SetObjectField(TEXT("premises"), Premises);

	TArray<TSharedPtr<FJsonValue>> Effects;
	for (const FExpectedEffect& Effect : Draft.ExpectedEffects)
	{
		TSharedPtr<FJsonObject> EffectObject = MakeShareable(new FJsonObject());
		EffectObject->SetStringField(TEXT("metric"), Effect.Metric);
		EffectObject->SetNumberField(TEXT("expected_delta"), Effect.ExpectedDelta);
		EffectObject->SetNumberField(TEXT("expected_value"), Effect.ExpectedValue);
		EffectObject->SetNumberField(TEXT("tolerance"), Effect.Tolerance);
		Effects.Add(MakeShareable(new FJsonValueObject(EffectObject)));
	}
	Payload->SetArrayField(TEXT("expected_effects"), Effects);

	FString Body;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
	FJsonSerializer::Serialize(Payload.ToSharedRef(), Writer);
	return Body;
}

void UResponsibilitySubsystem::EnrichWithQBRAIN(FResponsibilityDecision& Draft) const
{
	UQBRAINSubsystem* QBRAIN = GetQBRAIN();
	if (!QBRAIN)
	{
		return;
	}
	const FQBRAINVariantProjection* Recommended = nullptr;
	for (const FQBRAINVariantProjection& Projection : QBRAIN->LastProjections)
	{
		if (Projection.Variant == QBRAIN->RecommendedVariant)
		{
			Recommended = &Projection;
			break;
		}
	}
	Draft.QBRAINReason = QBRAIN->LastDecisionReason;
	switch (QBRAIN->RecommendedVariant)
	{
	case EQBRAINVariant::Gentle: Draft.QBRAINVariantText = TEXT("gentle"); break;
	case EQBRAINVariant::Bold: Draft.QBRAINVariantText = TEXT("bold"); break;
	case EQBRAINVariant::Balanced:
	default: Draft.QBRAINVariantText = TEXT("balanced"); break;
	}
	if (Recommended)
	{
		Draft.QBRAINDecisionScore = Recommended->DecisionScore;
		Draft.QBRAINMaxRisk = Recommended->MaxRisk;
		Draft.QBRAINMinFitness = Recommended->MinFitness;
		if (!Recommended->Points.IsEmpty())
		{
			const FQBRAINProjectionPoint& Terminal = Recommended->Points.Last();
			Draft.QBRAINProjectionText = FString::Printf(
				TEXT("wariant %s: wynik %.2f, ryzyko maks. %.2f, min fitness %.2f; punkt końcowy pokolenia %d: mean fitness %.2f, średnie zagrożenie %.2f, niepewność %.2f"),
				*Draft.QBRAINVariantText, Recommended->DecisionScore, Recommended->MaxRisk,
				Recommended->MinFitness, Terminal.Time.Generation, Terminal.MeanFitness,
				Terminal.AverageDanger, Terminal.Uncertainty);
		}
	}
	if (Draft.Premises.IsEmpty() && !Draft.QBRAINReason.IsEmpty())
	{
		FDecisionPremise Premise;
		Premise.SciClaim = Draft.QBRAINReason;
		Premise.Confidence = Recommended
			? FMath::Clamp(1.0f - Recommended->AverageUncertainty, 0.05f, 0.95f) : 0.5f;
		Premise.Evidence = TEXT("Projekcja Q-BRAIN 4D (przestrzeń 3D + zmienna czasu t).");
		Draft.Premises.Add(Premise);
	}
}

void UResponsibilitySubsystem::CaptureBaseline(FResponsibilityDecision& Draft) const
{
	for (FExpectedEffect& Effect : Draft.ExpectedEffects)
	{
		float BaselineValue = 0.0f;
		if (GetCurrentMetricValue(Effect.Metric, BaselineValue))
		{
			Draft.Baseline.Add(Effect.Metric, BaselineValue);
			if (!Effect.bHasExpectedValue)
			{
				Effect.ExpectedValue = BaselineValue + Effect.ExpectedDelta;
				Effect.bHasExpectedValue = true;
			}
		}
	}
}

FString UResponsibilitySubsystem::GenesisHash()
{
	return FMD5::HashAnsiString(TCHAR_TO_ANSI(TEXT("LastNeon::Responsibility::Genesis")));
}

FString UResponsibilitySubsystem::ComputeEntryHash(const FResponsibilityDecision& Decision)
{
	// Hash obejmuje pola rejestracji (niezmienne po zapisie) oraz
	// ogniwo poprzednika; ewaluacja i korekty nie naruszają łańcucha.
	const FString Material = FString::Printf(TEXT("%s|%d|%s|%s|%s|%s|%s|%s|%d|%s"),
		*Decision.PrevHash,
		Decision.Seq,
		*Decision.Id,
		*Decision.TimestampText,
		*DecisionTypeToCoreString(Decision.Type),
		*DecisionSourceToCoreString(Decision.Source),
		*Decision.Actor,
		*Decision.Title,
		Decision.Generation,
		*Decision.Description);
	return FMD5::HashAnsiString(TCHAR_TO_ANSI(*Material));
}

FResponsibilityDecision UResponsibilitySubsystem::AppendLocalDecision(FResponsibilityDecision Draft)
{
	if (LastLocalHash.IsEmpty())
	{
		LastLocalHash = GenesisHash();
	}
	Draft.Seq = NextLocalSeq++;
	Draft.Id = FString::Printf(TEXT("LOCAL-DEC-%06d"), Draft.Seq);
	Draft.bFromCore = false;
	Draft.bLocalOnly = true;
	Draft.PrevHash = LastLocalHash;
	Draft.EntryHash = ComputeEntryHash(Draft);
	LastLocalHash = Draft.EntryHash;
	FinalizeDecisionTexts(Draft);
	LocalLedger.Add(Draft);
	RebuildDecisionView();
	RefreshLocalStatus();
	return Draft;
}

bool UResponsibilitySubsystem::VerifyLocalChain() const
{
	FString ExpectedPrev = GenesisHash();
	for (const FResponsibilityDecision& Decision : LocalLedger)
	{
		if (Decision.PrevHash != ExpectedPrev)
		{
			return false;
		}
		if (ComputeEntryHash(Decision) != Decision.EntryHash)
		{
			return false;
		}
		ExpectedPrev = Decision.EntryHash;
	}
	return true;
}

bool UResponsibilitySubsystem::GetCurrentMetricValue(const FString& Metric, float& OutValue) const
{
	UNeonWorldSubsystem* Neon = GetNeon();
	if (!Neon)
	{
		return false;
	}
	const FString Key = Metric.ToLower();

	if (Key == TEXT("world_generation"))
	{
		OutValue = static_cast<float>(Neon->WorldGeneration);
		return true;
	}
	if (Key == TEXT("species_count"))
	{
		OutValue = static_cast<float>(Neon->Species.Num());
		return true;
	}
	if (Key == TEXT("mean_fitness") || Key == TEXT("min_fitness") || Key == TEXT("max_fitness"))
	{
		if (Neon->Species.IsEmpty())
		{
			return false;
		}
		float Sum = 0.0f;
		float Min = FLT_MAX;
		float Max = -FLT_MAX;
		for (const FNeonSpeciesState& Species : Neon->Species)
		{
			Sum += Species.Fitness;
			Min = FMath::Min(Min, Species.Fitness);
			Max = FMath::Max(Max, Species.Fitness);
		}
		OutValue = Key == TEXT("mean_fitness") ? Sum / Neon->Species.Num()
			: (Key == TEXT("min_fitness") ? Min : Max);
		return true;
	}
	if (Key == TEXT("seismic_regions"))
	{
		OutValue = static_cast<float>(Neon->GetSeismicRegions().Num());
		return true;
	}
	if (Key == TEXT("max_seismic_activity"))
	{
		int32 MaxActivity = 0;
		for (const FNeonRegionState& Region : Neon->Regions)
		{
			MaxActivity = FMath::Max(MaxActivity, Region.SeismicActivity);
		}
		OutValue = static_cast<float>(MaxActivity);
		return true;
	}
	if (Key == TEXT("avg_danger") || Key == TEXT("avg_neon") || Key == TEXT("avg_magic") || Key == TEXT("avg_vegetation"))
	{
		if (Neon->Regions.IsEmpty())
		{
			return false;
		}
		float Sum = 0.0f;
		for (const FNeonRegionState& Region : Neon->Regions)
		{
			Sum += Key == TEXT("avg_danger") ? Region.Danger
				: (Key == TEXT("avg_neon") ? Region.NeonLevel
				: (Key == TEXT("avg_magic") ? Region.MagicLevel : Region.Vegetation));
		}
		OutValue = Sum / Neon->Regions.Num();
		return true;
	}
	if (Key.StartsWith(TEXT("portal_open:")))
	{
		const FString PortalName = Metric.Mid(12);
		OutValue = Neon->IsPortalOpen(FName(*PortalName)) ? 1.0f : 0.0f;
		return true;
	}

	// Metryki regionalne: danger:Krakow, magic:Gdansk, ...
	FString Prefix;
	FString RegionName;
	if (Key.Split(TEXT(":"), &Prefix, &RegionName))
	{
		FString RegionOriginal = Metric.Mid(Prefix.Len() + 1);
		const int64 RegionValue = StaticEnum<ELastNeonRegion>()->GetValueByNameString(RegionOriginal);
		if (RegionValue == INDEX_NONE)
		{
			return false;
		}
		const FNeonRegionState State = Neon->GetRegionState(static_cast<ELastNeonRegion>(RegionValue));
		if (Prefix == TEXT("danger")) { OutValue = static_cast<float>(State.Danger); return true; }
		if (Prefix == TEXT("magic")) { OutValue = static_cast<float>(State.MagicLevel); return true; }
		if (Prefix == TEXT("vegetation")) { OutValue = static_cast<float>(State.Vegetation); return true; }
		if (Prefix == TEXT("neon")) { OutValue = static_cast<float>(State.NeonLevel); return true; }
		if (Prefix == TEXT("seismic_activity")) { OutValue = static_cast<float>(State.SeismicActivity); return true; }
	}
	return false;
}

bool UResponsibilitySubsystem::EvaluateLocalDecision(FResponsibilityDecision& Decision) const
{
	Decision.ActualEffects.Reset();
	float ErrorSum = 0.0f;
	int32 Measured = 0;
	bool bAllWithin = true;
	float WorstRatio = 0.0f;
	FString WorstMetric;

	for (const FExpectedEffect& Effect : Decision.ExpectedEffects)
	{
		float ActualValue = 0.0f;
		if (!GetCurrentMetricValue(Effect.Metric, ActualValue))
		{
			continue;
		}
		float ExpectedValue = Effect.ExpectedValue;
		if (!Effect.bHasExpectedValue)
		{
			if (const float* BaselineValue = Decision.Baseline.Find(Effect.Metric))
			{
				ExpectedValue = *BaselineValue + Effect.ExpectedDelta;
			}
			else
			{
				continue;
			}
		}
		FActualEffect Actual;
		Actual.Metric = Effect.Metric;
		Actual.ActualValue = ActualValue;
		const float BaselineValue = Decision.Baseline.Contains(Effect.Metric)
			? Decision.Baseline[Effect.Metric] : ExpectedValue - Effect.ExpectedDelta;
		Actual.ActualDelta = ActualValue - BaselineValue;
		Actual.AbsError = FMath::Abs(ActualValue - ExpectedValue);
		Actual.bWithinTolerance = Actual.AbsError <= Effect.Tolerance;
		Decision.ActualEffects.Add(Actual);
		ErrorSum += Actual.AbsError;
		Measured++;
		if (!Actual.bWithinTolerance)
		{
			bAllWithin = false;
			const float Ratio = Actual.AbsError / FMath::Max(Effect.Tolerance, 0.01f);
			if (Ratio > WorstRatio)
			{
				WorstRatio = Ratio;
				WorstMetric = Effect.Metric;
			}
		}
	}

	if (Measured == 0)
	{
		// Metryki nieznane lokalnie (np. moralność gracza): decyzja
		// zostaje pending — ewaluację wykona rdzeń NEON-a.
		return false;
	}

	Decision.Evaluation.bEvaluated = true;
	Decision.Evaluation.MeanAbsError = ErrorSum / Measured;
	Decision.Evaluation.EvaluatedAtText = FDateTime::UtcNow().ToIso8601();

	if (bAllWithin)
	{
		Decision.Status = EDecisionStatus::Evaluated;
		Decision.Evaluation.Verdict = TEXT("zgodne z oczekiwaniami");
		Decision.Evaluation.Details = FString::Printf(
			TEXT("Wszystkie zmierzone skutki (%d) mieszczą się w tolerancji. Średni błąd %.3f."),
			Measured, Decision.Evaluation.MeanAbsError);
		Decision.Error = FDecisionError();
	}
	else
	{
		Decision.Status = EDecisionStatus::ErrorDetected;
		Decision.Evaluation.Verdict = TEXT("rozbieżność skutków");
		Decision.Evaluation.Details = FString::Printf(
			TEXT("Skutek metryki %s wyszedł poza tolerancję (błąd %.2fx tolerancji). Średni błąd %.3f."),
			*WorstMetric, WorstRatio, Decision.Evaluation.MeanAbsError);

		float MinConfidence = 1.0f;
		for (const FDecisionPremise& Premise : Decision.Premises)
		{
			MinConfidence = FMath::Min(MinConfidence, Premise.Confidence);
		}
		Decision.Error.bHasError = true;
		Decision.Error.ErrorClass = MinConfidence < 0.5f
			? EDecisionErrorClass::PremiseError : EDecisionErrorClass::ProjectionError;
		Decision.Error.SeverityScore = FMath::Clamp(WorstRatio / 6.0f, 0.1f, 1.0f);
		Decision.Error.Severity = Decision.Error.SeverityScore >= 0.75f ? TEXT("wysoka")
			: (Decision.Error.SeverityScore >= 0.45f ? TEXT("średnia") : TEXT("niska"));
		Decision.Error.Description = FString::Printf(
			TEXT("Decyzja „%s”: rzeczywisty skutek metryki %s rozminął się z oczekiwaniem (%s)."),
			*Decision.Title, *WorstMetric, *DecisionErrorClassDisplayName(Decision.Error.ErrorClass));

		Decision.Correction.bHasCorrection = true;
		Decision.Correction.DecisionId = Decision.Id;
		Decision.Correction.Timestamp = FDateTime::UtcNow();
		Decision.Correction.TimestampText = Decision.Correction.Timestamp.ToIso8601();
		if (Decision.Error.ErrorClass == EDecisionErrorClass::PremiseError)
		{
			Decision.Correction.Description = TEXT("Przesłanka o niskiej pewności okazała się słabym fundamentem decyzji.");
			Decision.Correction.Action = TEXT("SCI: obniżyć wagę twierdzenia i wymagać dodatkowego dowodu przed podobną decyzją.");
		}
		else
		{
			Decision.Correction.Description = TEXT("Projekcja Q-BRAIN 4D przeszacowała lub niedoszacowała skutek decyzji.");
			Decision.Correction.Action = TEXT("Q-BRAIN: zwiększyć niepewność projekcji dla tej metryki i skrócić horyzont decyzji.");
		}
	}
	Decision.StatusText = DecisionStatusToCoreString(Decision.Status);
	FinalizeDecisionTexts(Decision);
	return true;
}

int32 UResponsibilitySubsystem::EvaluateLocalDueDecisions()
{
	const int32 Generation = GetCurrentGeneration();
	int32 Evaluated = 0;
	for (FResponsibilityDecision& Decision : LocalLedger)
	{
		if (Decision.Status != EDecisionStatus::Pending || Decision.DueGeneration > Generation)
		{
			continue;
		}
		if (EvaluateLocalDecision(Decision))
		{
			Evaluated++;
		}
	}
	if (Evaluated > 0)
	{
		RebuildDecisionView();
		CachedAudit = ComputeLocalAudit();
		RefreshLocalStatus();
		OnDecisionsUpdated.Broadcast();
		OnAuditUpdated.Broadcast(CachedAudit);
	}
	return Evaluated;
}

bool UResponsibilitySubsystem::MarkLocalDecisionCorrected(const FString& DecisionId)
{
	for (FResponsibilityDecision& Decision : LocalLedger)
	{
		if (Decision.Id == DecisionId && Decision.Status == EDecisionStatus::ErrorDetected)
		{
			Decision.Status = EDecisionStatus::Corrected;
			Decision.StatusText = DecisionStatusToCoreString(Decision.Status);
			if (!Decision.Correction.bHasCorrection)
			{
				Decision.Correction.bHasCorrection = true;
				Decision.Correction.DecisionId = Decision.Id;
				Decision.Correction.Description = TEXT("Korekta przyjęta przez admina Marcusa.");
				Decision.Correction.Timestamp = FDateTime::UtcNow();
				Decision.Correction.TimestampText = Decision.Correction.Timestamp.ToIso8601();
			}
			RebuildDecisionView();
			CachedAudit = ComputeLocalAudit();
			RefreshLocalStatus();
			OnDecisionsUpdated.Broadcast();
			OnAuditUpdated.Broadcast(CachedAudit);
			return true;
		}
	}
	return false;
}

FResponsibilityAudit UResponsibilitySubsystem::ComputeLocalAudit() const
{
	FResponsibilityAudit Audit;
	Audit.bAvailable = true;
	Audit.bFromCore = false;
	Audit.TotalDecisions = CachedDecisions.Num();
	const int32 Generation = GetCurrentGeneration();
	float ErrorSum = 0.0f;
	int32 Samples = 0;

	for (const FResponsibilityDecision& Decision : CachedDecisions)
	{
		Audit.ByType.FindOrAdd(DecisionTypeToCoreString(Decision.Type))++;
		Audit.BySource.FindOrAdd(DecisionSourceToCoreString(Decision.Source))++;
		if (Decision.Status == EDecisionStatus::Pending)
		{
			Audit.PendingCount++;
			if (Decision.DueGeneration <= Generation)
			{
				Audit.PendingDueIds.Add(Decision.Id);
			}
		}
		else
		{
			Audit.EvaluatedCount++;
		}
		if (Decision.Error.bHasError)
		{
			Audit.ErrorCount++;
			Audit.ErrorsByClass.FindOrAdd(DecisionErrorClassToCoreString(Decision.Error.ErrorClass))++;
			if (Decision.Error.SeverityScore >= 0.75f)
			{
				Audit.SeriousErrorIds.Add(Decision.Id);
				Audit.SeriousErrorsText.Add(FString::Printf(TEXT("%s — %s (%s, waga %s)"),
					*Decision.Id, *Decision.Title,
					*DecisionErrorClassDisplayName(Decision.Error.ErrorClass),
					*Decision.Error.Severity));
			}
		}
		for (const FActualEffect& Actual : Decision.ActualEffects)
		{
			ErrorSum += Actual.AbsError;
			Samples++;
		}
	}

	Audit.ProjectionSamples = Samples;
	Audit.ProjectionMeanAbsError = Samples > 0 ? ErrorSum / Samples : 0.0f;
	Audit.ChainEntries = LocalLedger.Num();
	Audit.bChainValid = VerifyLocalChain();
	Audit.SummaryText = FString::Printf(
		TEXT("Księga lokalna (offline): %d decyzji, %d ewaluowanych, %d błędów. Trafność projekcji: średni błąd %.3f (próbek %d). Łańcuch hashy: %s (%d wpisów). Należne do ewaluacji: %d."),
		Audit.TotalDecisions, Audit.EvaluatedCount, Audit.ErrorCount,
		Audit.ProjectionMeanAbsError, Audit.ProjectionSamples,
		Audit.bChainValid ? TEXT("nienaruszony") : TEXT("USZKODZONY"),
		Audit.ChainEntries, Audit.PendingDueIds.Num());
	return Audit;
}

void UResponsibilitySubsystem::UpsertCoreDecision(const FResponsibilityDecision& Decision)
{
	for (FResponsibilityDecision& Existing : CoreDecisions)
	{
		if (Existing.Id == Decision.Id)
		{
			Existing = Decision;
			return;
		}
	}
	CoreDecisions.Add(Decision);
}

void UResponsibilitySubsystem::RebuildDecisionView()
{
	CachedDecisions = CoreDecisions;
	for (const FResponsibilityDecision& Local : LocalLedger)
	{
		bool bAlreadyInCore = false;
		for (const FResponsibilityDecision& Core : CoreDecisions)
		{
			if (Core.Id == Local.Id)
			{
				bAlreadyInCore = true;
				break;
			}
		}
		if (!bAlreadyInCore)
		{
			CachedDecisions.Add(Local);
		}
	}
	CachedDecisions.Sort([](const FResponsibilityDecision& A, const FResponsibilityDecision& B)
	{
		if (A.Timestamp != B.Timestamp)
		{
			return A.Timestamp > B.Timestamp;
		}
		return A.Seq > B.Seq;
	});
}

void UResponsibilitySubsystem::RefreshLocalStatus()
{
	if (!CachedAudit.bFromCore)
	{
		CachedAudit = ComputeLocalAudit();
	}
	LastStatusText = FString::Printf(
		TEXT("Algorithmic Responsibility — %s. Decyzji w księdze: %d (lokalnych offline: %d), ewaluowanych: %d, błędów: %d, należnych: %d. Łańcuch: %s."),
		bCoreReachable ? TEXT("rdzeń NEON-a połączony") : TEXT("tryb offline (księga lokalna)"),
		CachedDecisions.Num(), LocalLedger.Num(), CachedAudit.EvaluatedCount,
		CachedAudit.ErrorCount, CachedAudit.PendingDueIds.Num(),
		CachedAudit.bChainValid ? TEXT("nienaruszony") : TEXT("USZKODZONY"));
}

FString UResponsibilitySubsystem::FormatDecisionSummaryLine(const FResponsibilityDecision& Decision)
{
	return FString::Printf(TEXT("%s • %s • %s • %s — %s"),
		*Decision.Id,
		*DecisionTypeDisplayName(Decision.Type),
		*DecisionStatusDisplayName(Decision.Status),
		*DecisionSourceDisplayName(Decision.Source),
		*Decision.Title);
}

FString UResponsibilitySubsystem::FormatDecisionDetails(const FResponsibilityDecision& Decision)
{
	FString Text = FormatDecisionSummaryLine(Decision) + TEXT("\n");
	Text += FString::Printf(TEXT("Wykonawca: %s | Pokolenie: %d (ewaluacja od pokolenia %d) | %s | %s\n"),
		*Decision.Actor, Decision.Generation, Decision.DueGeneration,
		*Decision.TimestampText, Decision.bFromCore ? TEXT("księga rdzenia") : TEXT("księga lokalna"));
	if (!Decision.Description.IsEmpty())
	{
		Text += Decision.Description + TEXT("\n");
	}
	Text += TEXT("\nPrzesłanki:\n");
	Text += Decision.PremisesText.IsEmpty() ? TEXT("(brak zapisanych przesłanek)\n") : Decision.PremisesText + TEXT("\n");
	if (!Decision.BaselineText.IsEmpty())
	{
		Text += TEXT("Stan bazowy: ") + Decision.BaselineText + TEXT("\n");
	}

	Text += TEXT("\nSkutki (oczekiwane -> rzeczywiste):\n");
	if (Decision.ExpectedEffects.IsEmpty())
	{
		Text += TEXT("(brak oczekiwanych skutków)\n");
	}
	for (const FExpectedEffect& Expected : Decision.ExpectedEffects)
	{
		const FActualEffect* Actual = nullptr;
		for (const FActualEffect& Candidate : Decision.ActualEffects)
		{
			if (Candidate.Metric == Expected.Metric)
			{
				Actual = &Candidate;
				break;
			}
		}
		if (Actual)
		{
			Text += FString::Printf(TEXT("• %s: oczekiwano %.3f (Δ %+.3f, tol %.3f) -> zmierzono %.3f (Δ %+.3f, błąd %.3f) %s\n"),
				*Expected.Metric, Expected.ExpectedValue, Expected.ExpectedDelta, Expected.Tolerance,
				Actual->ActualValue, Actual->ActualDelta, Actual->AbsError,
				Actual->bWithinTolerance ? TEXT("[w tolerancji]") : TEXT("[POZA TOLERANCJĄ]"));
		}
		else
		{
			Text += FString::Printf(TEXT("• %s: oczekiwano %.3f (Δ %+.3f, tol %.3f) -> jeszcze niezmierzone\n"),
				*Expected.Metric, Expected.ExpectedValue, Expected.ExpectedDelta, Expected.Tolerance);
		}
	}

	if (Decision.Evaluation.bEvaluated)
	{
		Text += FString::Printf(TEXT("\nEwaluacja: %s. %s\n"), *Decision.Evaluation.Verdict, *Decision.Evaluation.Details);
	}
	if (Decision.Error.bHasError)
	{
		Text += FString::Printf(TEXT("\nBŁĄD (%s, waga %s): %s\n"),
			*DecisionErrorClassDisplayName(Decision.Error.ErrorClass),
			*Decision.Error.Severity, *Decision.Error.Description);
	}
	if (Decision.Correction.bHasCorrection)
	{
		Text += FString::Printf(TEXT("Korekta: %s %s\n"), *Decision.Correction.Description, *Decision.Correction.Action);
	}
	Text += FString::Printf(TEXT("\nŁańcuch: prev %s -> entry %s"),
		*ShortHash(Decision.PrevHash), *ShortHash(Decision.EntryHash));
	return Text;
}

FString UResponsibilitySubsystem::GetAuditText() const
{
	FString Text = TEXT("AUDYT KSIĘGI ODPOWIEDZIALNOŚCI\n");
	Text += LastStatusText + TEXT("\n");
	Text += CachedAudit.SummaryText + TEXT("\n");
	Text += FString::Printf(TEXT("Trafność projekcji Q-BRAIN: średni błąd bezwzględny %.3f na %d zmierzonych skutkach.\n"),
		CachedAudit.ProjectionMeanAbsError, CachedAudit.ProjectionSamples);
	Text += FString::Printf(TEXT("Integralność łańcucha hashy: %s (%d wpisów).\n"),
		CachedAudit.bChainValid ? TEXT("nienaruszona") : TEXT("USZKODZONA"), CachedAudit.ChainEntries);

	if (!CachedAudit.ErrorsByClass.IsEmpty())
	{
		Text += TEXT("Błędy wg klas:\n");
		for (const TPair<FString, int32>& Pair : CachedAudit.ErrorsByClass)
		{
			Text += FString::Printf(TEXT("• %s: %d\n"),
				*DecisionErrorClassDisplayName(DecisionErrorClassFromString(Pair.Key)), Pair.Value);
		}
	}
	if (!CachedAudit.SeriousErrorsText.IsEmpty())
	{
		Text += TEXT("Błędy poważne:\n");
		for (const FString& Serious : CachedAudit.SeriousErrorsText)
		{
			Text += TEXT("• ") + Serious + TEXT("\n");
		}
	}
	if (!CachedAudit.PendingDueIds.IsEmpty())
	{
		Text += TEXT("Decyzje należne do ewaluacji: ") + FString::Join(CachedAudit.PendingDueIds, TEXT(", ")) + TEXT("\n");
	}
	return Text;
}

FString UResponsibilitySubsystem::GetAdminLedgerText() const
{
	FString Text = TEXT("ALGORITHMIC RESPONSIBILITY — księga decyzji NEON-a\n");
	Text += TEXT("Śledzenie decyzji, przesłanek, skutków i błędów. Księga jest audytowalna przez admina Marcusa.\n");
	Text += GetAuditText() + TEXT("\n--- WPISY KSIĘGI (chronologicznie) ---\n");
	if (CachedDecisions.IsEmpty())
	{
		Text += TEXT("(księga jest pusta — NEON nie podjął jeszcze decyzji objętych odpowiedzialnością)\n");
		return Text;
	}
	for (int32 Index = CachedDecisions.Num() - 1; Index >= 0; --Index)
	{
		Text += TEXT("\n") + FormatDecisionDetails(CachedDecisions[Index]) + TEXT("\n");
	}
	return Text;
}
