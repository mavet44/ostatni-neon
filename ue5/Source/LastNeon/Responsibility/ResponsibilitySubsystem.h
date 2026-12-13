#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Interfaces/IHttpRequest.h"
#include "Responsibility/ResponsibilityTypes.h"
#include "ResponsibilitySubsystem.generated.h"

class UNeonWorldSubsystem;
class UQBRAINSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnResponsibilityDecisionsUpdated);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnResponsibilityAuditUpdated, FResponsibilityAudit, Audit);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnResponsibilityDecisionRegistered, FResponsibilityDecision, Decision);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnResponsibilityErrorsUpdated);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnResponsibilityEvaluationCompleted, int32, EvaluatedCount);

/**
 * Algorithmic Responsibility — klient księgi decyzji NEON-a w UE5.
 *
 * Definicja Wiktora: „Algorithmic Responsibility — system
 * odpowiedzialności algorytmicznej: śledzenie decyzji, przesłanek,
 * skutków i błędów."
 *
 * Podsystem prowadzi lustro księgi rdzenia NEON-a (endpointy
 * /responsibility/*): pobiera decyzje, audyt, błędy i korekty,
 * rejestruje decyzje gry (zamknięcia portali, zadania losu,
 * trzęsienia, ewolucje) z przesłankami SCI i projekcją Q-BRAIN 4D
 * oraz zleca ewaluację decyzji należnych. Gdy rdzeń jest
 * niedostępny, działa lokalna księga offline: wpisy w pamięci
 * połączone łańcuchem hashy MD5, ewaluacja skutków względem metryk
 * bieżącego stanu świata i audyt liczony lokalnie — admin Marcus
 * widzi tę samą księgę w panelu niezależnie od trybu.
 */
UCLASS()
class LASTNEON_API UResponsibilitySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Widok księgi: decyzje rdzenia + lokalne wpisy offline (najnowsze pierwsze). */
	UPROPERTY(BlueprintReadOnly, Category = "Responsibility")
	TArray<FResponsibilityDecision> CachedDecisions;

	/** Ostatni audyt księgi (z rdzenia albo policzony lokalnie). */
	UPROPERTY(BlueprintReadOnly, Category = "Responsibility")
	FResponsibilityAudit CachedAudit;

	/** Decyzje z wykrytymi błędami (endpoint /responsibility/errors). */
	UPROPERTY(BlueprintReadOnly, Category = "Responsibility")
	TArray<FResponsibilityDecision> CachedErrorDecisions;

	/** Korekty błędów zgłoszone przez rdzeń / księgę lokalną. */
	UPROPERTY(BlueprintReadOnly, Category = "Responsibility")
	TArray<FDecisionCorrection> CachedCorrections;

	/** Czy ostatnia wymiana z rdzeniem NEON-a się powiodła. */
	UPROPERTY(BlueprintReadOnly, Category = "Responsibility")
	bool bCoreReachable = false;

	/** Status tekstowy księgi dla panelu admina (tryb, liczby, łańcuch). */
	UPROPERTY(BlueprintReadOnly, Category = "Responsibility")
	FString LastStatusText;

	UPROPERTY(BlueprintAssignable, Category = "Responsibility")
	FOnResponsibilityDecisionsUpdated OnDecisionsUpdated;

	UPROPERTY(BlueprintAssignable, Category = "Responsibility")
	FOnResponsibilityAuditUpdated OnAuditUpdated;

	UPROPERTY(BlueprintAssignable, Category = "Responsibility")
	FOnResponsibilityDecisionRegistered OnDecisionRegistered;

	UPROPERTY(BlueprintAssignable, Category = "Responsibility")
	FOnResponsibilityErrorsUpdated OnErrorsUpdated;

	UPROPERTY(BlueprintAssignable, Category = "Responsibility")
	FOnResponsibilityEvaluationCompleted OnEvaluationCompleted;

	/** Pobiera listę decyzji z rdzenia; offline pokazuje księgę lokalną. */
	UFUNCTION(BlueprintCallable, Category = "Responsibility")
	void RequestDecisions(int32 Limit = 50, const FString& StatusFilter = TEXT(""), const FString& TypeFilter = TEXT(""));

	/** Pobiera jedną decyzję z rdzenia i aktualizuje widok księgi. */
	UFUNCTION(BlueprintCallable, Category = "Responsibility")
	void RequestDecision(const FString& DecisionId);

	/** Pobiera audyt księgi; offline liczy audyt z księgi lokalnej. */
	UFUNCTION(BlueprintCallable, Category = "Responsibility")
	void RequestAudit();

	/** Pobiera błędy i korekty; offline wyprowadza je z widoku księgi. */
	UFUNCTION(BlueprintCallable, Category = "Responsibility")
	void RequestErrors();

	/**
	 * Ewaluacja decyzji: puste Id = wszystkie należne (po horyzoncie).
	 * Bez rdzenia ewaluuje lokalne wpisy względem metryk świata.
	 */
	UFUNCTION(BlueprintCallable, Category = "Responsibility")
	void RequestEvaluate(const FString& DecisionId = TEXT(""));

	/** Odświeżenie kompletu księgi: decyzje + audyt + błędy. */
	UFUNCTION(BlueprintCallable, Category = "Responsibility")
	void RequestAll();

	/**
	 * Rejestruje decyzję gry w księdze (POST /responsibility/decision).
	 * Przesłanki wzbogaca o projekcję Q-BRAIN 4D, a oczekiwane skutki
	 * o stan bazowy metryk; przy niedostępnym rdzeniu zapisuje wpis
	 * do lokalnej księgi offline z łańcuchem hashy.
	 */
	UFUNCTION(BlueprintCallable, Category = "Responsibility")
	void RegisterGameDecision(
		EDecisionType Type,
		const FString& Title,
		const FString& Description,
		EDecisionSource Source,
		const FString& Actor,
		const TArray<FDecisionPremise>& Premises,
		const TArray<FExpectedEffect>& ExpectedEffects,
		int32 HorizonGenerations = 1);

	/**
	 * Uproszczona rejestracja: jedna przesłanka i jeden oczekiwany
	 * skutek (metryka + delta + tolerancja). Wartość oczekiwana jest
	 * liczona ze stanu bazowego metryki w chwili decyzji.
	 */
	UFUNCTION(BlueprintCallable, Category = "Responsibility")
	void RegisterSimpleDecision(
		EDecisionType Type,
		const FString& Title,
		const FString& Description,
		EDecisionSource Source,
		const FString& Actor,
		const FString& PremiseText,
		const FString& Metric,
		float ExpectedDelta,
		float Tolerance,
		int32 HorizonGenerations = 1);

	/** Decyzja z widoku księgi po identyfikatorze; false = brak wpisu. */
	UFUNCTION(BlueprintPure, Category = "Responsibility")
	bool GetDecisionById(const FString& DecisionId, FResponsibilityDecision& OutDecision) const;

	/** Decyzje oczekujące, których horyzont już minął. */
	UFUNCTION(BlueprintPure, Category = "Responsibility")
	TArray<FResponsibilityDecision> GetPendingDueDecisions() const;

	/** Tekst całej księgi dla HUD admina (chronologicznie). */
	UFUNCTION(BlueprintPure, Category = "Responsibility")
	FString GetAdminLedgerText() const;

	/** Tekst sekcji audytu dla HUD admina. */
	UFUNCTION(BlueprintPure, Category = "Responsibility")
	FString GetAuditText() const;

	/** Jednolinijkowe podsumowanie decyzji (lista panelu admina). */
	static FString FormatDecisionSummaryLine(const FResponsibilityDecision& Decision);

	/** Pełne szczegóły decyzji: przesłanki, skutki, błąd, korekta. */
	static FString FormatDecisionDetails(const FResponsibilityDecision& Decision);

	/** Ewaluacja lokalnych wpisów należnych; zwraca liczbę ewaluowanych. */
	UFUNCTION(BlueprintCallable, Category = "Responsibility")
	int32 EvaluateLocalDueDecisions();

	/** Oznacza lokalny wpis z błędem jako skorygowany (akcja admina). */
	UFUNCTION(BlueprintCallable, Category = "Responsibility")
	bool MarkLocalDecisionCorrected(const FString& DecisionId);

	/** Weryfikacja łańcucha hashy lokalnej księgi offline. */
	UFUNCTION(BlueprintPure, Category = "Responsibility")
	bool VerifyLocalChain() const;

	/** Lokalna księga offline (wpisy zapisane bez rdzenia). */
	UFUNCTION(BlueprintPure, Category = "Responsibility")
	TArray<FResponsibilityDecision> GetLocalLedger() const { return LocalLedger; }

	/**
	 * Bieżąca wartość metryki świata do ewaluacji skutków.
	 * Metryki: mean_fitness, min_fitness, max_fitness, species_count,
	 * avg_danger, avg_neon, avg_magic, avg_vegetation,
	 * seismic_regions, max_seismic_activity, world_generation oraz
	 * regionalne danger:/magic:/vegetation:/neon:/seismic_activity:
	 * <Region> i portal_open:<NazwaPortalu>. False = metryka nieznana
	 * lokalnie (ewaluacja zostaje dla rdzenia).
	 */
	UFUNCTION(BlueprintPure, Category = "Responsibility")
	bool GetCurrentMetricValue(const FString& Metric, float& OutValue) const;

private:
	UNeonWorldSubsystem* GetNeon() const;
	UQBRAINSubsystem* GetQBRAIN() const;
	FString GetCoreEndpoint() const;
	int32 GetCurrentGeneration() const;

	void SendGet(const FString& Path, void (UResponsibilitySubsystem::*Callback)(FHttpRequestPtr, FHttpResponsePtr, bool));
	void SendPostJson(const FString& Path, const FString& Body, void (UResponsibilitySubsystem::*Callback)(FHttpRequestPtr, FHttpResponsePtr, bool));

	void OnDecisionsResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void OnDecisionResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void OnRegisterResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void OnEvaluateResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void OnErrorsResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void OnAuditResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);

	bool ParseDecisionsJson(const FString& Json, TArray<FResponsibilityDecision>& OutDecisions) const;
	bool ParseSingleDecisionJson(const FString& Json, FResponsibilityDecision& OutDecision) const;
	bool ParseEvaluateJson(const FString& Json, TArray<FResponsibilityDecision>& OutEvaluated) const;
	bool ParseErrorsJson(const FString& Json, TArray<FResponsibilityDecision>& OutErrorDecisions, TArray<FDecisionCorrection>& OutCorrections) const;
	bool ParseAuditJson(const FString& Json, FResponsibilityAudit& OutAudit) const;

	static bool ParseDecisionObject(const TSharedPtr<FJsonObject>& Object, FResponsibilityDecision& OutDecision);
	static void ParsePremisesObject(const TSharedPtr<FJsonObject>& Object, FResponsibilityDecision& OutDecision);
	static FDecisionPremise ParsePremiseValue(const TSharedPtr<FJsonValue>& Value);
	static FExpectedEffect ParseExpectedEffectObject(const TSharedPtr<FJsonObject>& Object);
	static FActualEffect ParseActualEffectObject(const TSharedPtr<FJsonObject>& Object);
	static FDecisionError ParseErrorObject(const TSharedPtr<FJsonObject>& Object);
	static FDecisionCorrection ParseCorrectionObject(const TSharedPtr<FJsonObject>& Object);
	static FString JsonObjectToString(const TSharedPtr<FJsonObject>& Object);
	static FString GetStringFieldAny(const TSharedPtr<FJsonObject>& Object, const TArray<FString>& FieldNames);
	static bool GetNumberFieldAny(const TSharedPtr<FJsonObject>& Object, const TArray<FString>& FieldNames, double& OutValue);
	static FDateTime ParseDateTime(const FString& Text);
	static FString BuildPremisesText(const FResponsibilityDecision& Decision);
	static FString BuildBaselineText(const TMap<FString, float>& Baseline);
	static void FinalizeDecisionTexts(FResponsibilityDecision& Decision);

	/** Buduje treść POST /responsibility/decision ze szkicu decyzji. */
	FString BuildRegisterPayload(const FResponsibilityDecision& Draft) const;

	/** Dopisuje projekcję Q-BRAIN 4D jako przesłankę decyzji. */
	void EnrichWithQBRAIN(FResponsibilityDecision& Draft) const;

	/** Zapisuje stan bazowy metryk i uzupełnia wartości oczekiwane. */
	void CaptureBaseline(FResponsibilityDecision& Draft) const;

	/** Zapis decyzji do lokalnej księgi offline (łańcuch hashy). */
	FResponsibilityDecision AppendLocalDecision(FResponsibilityDecision Draft);

	/** Hash wpisu księgi z pól rejestracji i hasha poprzednika. */
	static FString ComputeEntryHash(const FResponsibilityDecision& Decision);

	/** Hash startowy łańcucha lokalnej księgi. */
	static FString GenesisHash();

	/** Ewaluacja jednego lokalnego wpisu; false = metryki nieznane lokalnie. */
	bool EvaluateLocalDecision(FResponsibilityDecision& Decision) const;

	/** Audyt policzony z bieżącego widoku księgi (tryb offline). */
	FResponsibilityAudit ComputeLocalAudit() const;

	/** Widok księgi = decyzje rdzenia + lokalne wpisy offline. */
	void RebuildDecisionView();

	/** Wstawia / aktualizuje decyzję rdzenia w cache. */
	void UpsertCoreDecision(const FResponsibilityDecision& Decision);

	/** Odświeża status tekstowy i audyt lokalny po zmianie księgi. */
	void RefreshLocalStatus();

	TArray<FResponsibilityDecision> CoreDecisions;
	TArray<FResponsibilityDecision> LocalLedger;
	TArray<FResponsibilityDecision> PendingRegistrations;
	int32 NextLocalSeq = 1;
	FString LastLocalHash;
};
