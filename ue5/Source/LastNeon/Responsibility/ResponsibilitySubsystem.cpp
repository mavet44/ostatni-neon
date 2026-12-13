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
		OnEvaluationCompleted.Broadcast(Evaluated.Num());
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
			UpsertCoreDecision(Decision);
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
