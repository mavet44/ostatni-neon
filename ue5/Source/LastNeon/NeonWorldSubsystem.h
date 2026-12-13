#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "LastNeonTypes.h"
#include "FateComponent.h"
#include "SCI/SCITypes.h"
#include "Interfaces/IHttpRequest.h"
#include "Dom/JsonObject.h"
#include "NeonWorldSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWorldEvent, FNeonWorldEvent, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnNeonMessage, FString, Title, FString, Message);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSCIUpdated);

/**
 * NEON — bóg świata Last Neon i całego Meta Universum.
 *
 * NEON ma własny rdzeń OSOBNY od kodu i algorytmu gry: ten podsystem jest
 * wyłącznie interfejsem świata do rdzenia NEON-a. Rdzeń działa poza grą
 * (serwer/HTTP API) i podejmuje decyzje z samokrytycyzmem; gra wykonuje
 * jego decyzje: ewolucję gatunków, wydarzenia, dostrajanie fabuły.
 * Gdy rdzeń jest niedostępny, podsystem prowadzi lokalną symulację
 * zastępczą według tych samych reguł (tryb offline bety).
 */
UCLASS()
class LASTNEON_API UNeonWorldSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Adres rdzenia NEON-a (serwer świata). Pusty = tryb offline bety. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NEON")
	FString NeonCoreEndpoint;

	UPROPERTY(BlueprintReadOnly, Category = "NEON")
	int32 WorldGeneration = 0;

	UPROPERTY(BlueprintReadOnly, Category = "NEON")
	TArray<FNeonSpeciesState> Species;

	UPROPERTY(BlueprintReadOnly, Category = "NEON")
	TArray<FNeonRegionState> Regions;

	UPROPERTY(BlueprintReadOnly, Category = "NEON")
	FNeonWorldEvent TodaysEvent;

	UPROPERTY(BlueprintAssignable, Category = "NEON")
	FOnWorldEvent OnWorldEvent;

	UPROPERTY(BlueprintAssignable, Category = "NEON")
	FOnNeonMessage OnNeonMessage;

	/** Rejestr twierdzeń SCI pobrany z rdzenia NEON-a (widok admina). */
	UPROPERTY(BlueprintReadOnly, Category = "NEON|SCI|Admin")
	TArray<FNeonSCIClaim> SCIClaims;

	/** Dziennik błędów i lekcji SCI pobrany z rdzenia NEON-a. */
	UPROPERTY(BlueprintReadOnly, Category = "NEON|SCI|Admin")
	TArray<FNeonSCIError> SCIErrors;

	/** Ostatnie jedno zdanie samokrytyki NEON-a z cyklu SCI. */
	UPROPERTY(BlueprintReadOnly, Category = "NEON|SCI|Admin")
	FString LastSelfCriticismSentence;

	UPROPERTY(BlueprintAssignable, Category = "NEON|SCI|Admin")
	FOnSCIUpdated OnSCIUpdated;

	/** Start zegara świata (wywołuje GameMode po wejściu do świata). */
	UFUNCTION(BlueprintCallable, Category = "NEON")
	void StartWorldClock();

	/** Godzina świata = prawdziwy zegar gracza (czwarty wymiar). */
	UFUNCTION(BlueprintPure, Category = "NEON")
	float GetWorldHour() const;

	UFUNCTION(BlueprintPure, Category = "NEON")
	bool IsNight() const;

	/** Analiza czynu gracza i dostrojenie fabuły. */
	UFUNCTION(BlueprintCallable, Category = "NEON")
	void OnPlayerDeed(AActor* Player, ELastNeonDeed Deed, float MoralityScore);

	/**
	 * Czyn zabójstwa/pojmania: NEON jako karma rozlicza go w rdzeniu
	 * (karma wraca w czasie, kontrakty łowcy/gildii, konsekwencje fabularne:
	 * puste domy, zamknięte rynki, żałoba, zadania zastępcze).
	 */
	UFUNCTION(BlueprintCallable, Category = "NEON|Karma")
	void OnPlayerKillDeed(AActor* Player, ELastNeonDeed Deed, float MoralityScore, const FKillDeedContext& Context);

	/** Pobiera karmę gracza z rdzenia (GET /karma?player=) do KarmaComponent. */
	UFUNCTION(BlueprintCallable, Category = "NEON|Karma")
	void RequestKarmaFromCore(const FString& PlayerName);

	/** Czy portal jest otwarty dla gracza (wydarzenia świata + karma gracza). */
	UFUNCTION(BlueprintPure, Category = "NEON|Karma")
	bool IsPortalOpenForPlayer(FName PortalName, AActor* Player) const;

	/** Zwraca zadanie losu dopasowane do ścieżki gracza. */
	UFUNCTION(BlueprintCallable, Category = "NEON")
	FLastNeonQuestState GetFateQuestForPlayer(float MoralityScore) const;

	/** Zadania wspólne — identyczne dla wszystkich graczy. */
	UFUNCTION(BlueprintCallable, Category = "NEON")
	TArray<FLastNeonQuestState> GetSharedQuests() const;

	/** Pełny cykl ewolucji świata (samokrytycyzm: 3 warianty, wybór najlepszego). */
	UFUNCTION(BlueprintCallable, Category = "NEON")
	void RunEvolutionCycle();

	// --- Self-Critical Intelligence (SCI) ---

	/** Pobiera rejestr twierdzeń SCI z rdzenia NEON-a (GET /sci/claims). */
	UFUNCTION(BlueprintCallable, Category = "NEON|SCI|Admin")
	void RequestSCIClaimsFromCore();

	/** Pobiera dziennik błędów SCI z rdzenia NEON-a (GET /sci/errors). */
	UFUNCTION(BlueprintCallable, Category = "NEON|SCI|Admin")
	void RequestSCIErrorsFromCore();

	/** Dodaje twierdzenie admina/NEON-a; opcjonalnie od razu pełny cykl SCI. */
	UFUNCTION(BlueprintCallable, Category = "NEON|SCI|Admin")
	void SubmitSCIClaim(const FString& ClaimText, bool bRunCycle = true);

	/** Uruchamia pełny cykl SCI dla istniejącego twierdzenia (POST /sci/cycle). */
	UFUNCTION(BlueprintCallable, Category = "NEON|SCI|Admin")
	void RunSCICycleForClaim(const FString& ClaimId);

	UFUNCTION(BlueprintPure, Category = "NEON|SCI|Admin")
	FString GetLastSelfCriticismSentence() const { return LastSelfCriticismSentence; }

	/**
	 * Dokleja do raportu NEON-a jedno zdanie samokrytyki z cyklu SCI.
	 * Raport bez zdania samokrytyki jest niekompletny według reguły SCI.
	 */
	UFUNCTION(BlueprintPure, Category = "NEON|SCI|Admin")
	FString BuildNeonReportWithSelfCriticism(const FString& BaseReport) const;

	UFUNCTION(BlueprintPure, Category = "NEON")
	FNeonRegionState GetRegionState(ELastNeonRegion Region) const;

	/** Aktywność sejsmiczna regionu 0-10 (0 = region bezpieczny sejsmicznie). */
	UFUNCTION(BlueprintPure, Category = "NEON|Seismic")
	int32 GetSeismicActivity(ELastNeonRegion Region) const;

	/** Czy region jest strefą sejsmiczną (tylko tam występują trzęsienia ziemi). */
	UFUNCTION(BlueprintPure, Category = "NEON|Seismic")
	bool IsSeismicRegion(ELastNeonRegion Region) const { return GetSeismicActivity(Region) > 0; }

	/** Regiony sejsmiczne świata (zawsze tylko mniejszość regionów). */
	UFUNCTION(BlueprintPure, Category = "NEON|Seismic")
	TArray<ELastNeonRegion> GetSeismicRegions() const;

	/**
	 * NEON zapowiada trzęsienie ziemi: wydarzenie świata + głos NEON-a
	 * do graczy i admina. Wywołuje SeismicSubsystem przy wstrząsie.
	 */
	UFUNCTION(BlueprintCallable, Category = "NEON|Seismic")
	void AnnounceEarthquake(ELastNeonRegion Region, float Magnitude, bool bAftershock);

	// --- Portale NEON-a (rzadka, magiczna alternatywa dla dróg) ---

	/**
	 * Czy portal jest otwarty. NEON zamyka portale przy wydarzeniach
	 * świata: trzęsienie lub burza neonowa w regionie któregokolwiek
	 * końca trasy zamyka portal do końca wydarzenia. Rdzeń NEON-a
	 * (serwer) jest źródłem prawdy; offline obowiązują te same reguły.
	 */
	UFUNCTION(BlueprintPure, Category = "NEON|Portals")
	bool IsPortalOpen(FName PortalName) const;

	/** Powód zamknięcia portalu (UI); "" gdy otwarty. */
	UFUNCTION(BlueprintPure, Category = "NEON|Portals")
	FString GetPortalClosedReason(FName PortalName) const;

	/** NEON zamyka/otwiera portal (admin, wydarzenia, rdzeń serwera). */
	UFUNCTION(BlueprintCallable, Category = "NEON|Portals")
	void SetPortalClosedByNeon(FName PortalName, bool bClosed, const FString& Reason);

	/** Zgłasza trzęsienie do rdzenia NEON-a (POST /earthquake): rdzeń zmienia region. */
	UFUNCTION(BlueprintCallable, Category = "NEON|Seismic")
	void ReportEarthquakeToCore(ELastNeonRegion Region, float Magnitude);

	// --- Algorithmic Responsibility (księga decyzji NEON-a) ---

	/**
	 * Oznacza najbliższe trzęsienie w regionie jako komendę admina
	 * Marcusa, by księga odpowiedzialności zapisała je ze źródłem
	 * admin_command. Wywołuje PlayerController przed wymuszeniem
	 * wstrząsu; znacznik wygasa po 30 s.
	 */
	UFUNCTION(BlueprintCallable, Category = "NEON|Responsibility")
	void MarkNextEarthquakeAsAdminCommand(ELastNeonRegion Region);

	/** Czyści znacznik komendy admina (np. wstrząs odrzucony: region bezpieczny). */
	UFUNCTION(BlueprintCallable, Category = "NEON|Responsibility")
	void ClearPendingAdminEarthquake();

private:
	void InitializeWorldState();
	void UpdateSunAndMoon();
	void GenerateDailyEvent();
	void SendDeedToCore(AActor* Player, ELastNeonDeed Deed, float MoralityScore);
	void SendKillDeedToCore(AActor* Player, ELastNeonDeed Deed, float MoralityScore, const FKillDeedContext& Context);
	void OnKarmaResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	/** Stosuje widok karmy rdzenia (karma_view) do KarmaComponent gracza. */
	void ApplyKarmaJson(AActor* Player, const TSharedPtr<FJsonObject>& KarmaObject);
	/** Nazwa konta gracza dla rdzenia (konto, inaczej nazwa aktora). */
	FString ResolveCorePlayerName(AActor* Player) const;
	void OnDeedResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void RunLocalEvolutionCycle();
	void OnEvolveResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void RequestWorldStateFromCore();
	void OnEarthquakeReportResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	/** Przesuwa aktywność sejsmiczną między regionami (niezmiennik: 1-3 regiony sejsmiczne). */
	void ShiftSeismicActivity(FRandomStream& Stream);
	void OnCoreWorldStateResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void OnSCIClaimsResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void OnSCIErrorsResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void OnSCICycleResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void SendSCIRequest(const FString& Path, const FString& Verb, const FString& Body,
		void (UNeonWorldSubsystem::*Callback)(FHttpRequestPtr, FHttpResponsePtr, bool));
	FNeonSCIClaim ParseSCIClaimJson(const TSharedPtr<FJsonObject>& Object) const;
	FNeonSCIError ParseSCIErrorJson(const TSharedPtr<FJsonObject>& Object) const;
	void UpsertSCIClaim(const FNeonSCIClaim& Claim);
	void RunLocalSCIEvolutionCritique(int32 BestVariant, const TArray<float>& VariantScores);
	float ScoreEvolutionVariant(int32 VariantIndex, const FRandomStream& Stream) const;
	void ApplyEvolutionVariant(int32 VariantIndex, FRandomStream& Stream);

	// Rejestracje decyzji w księdze odpowiedzialności (tylko dopiski:
	// nie zmieniają logiki gry, działają też bez podsystemu księgi).
	void RegisterPortalClosureDecision(FName PortalName, const FString& Reason);
	void RegisterFateQuestDecision(AActor* Player, ELastNeonDeed Deed, float MoralityBefore, float MoralityAfter);
	void RegisterEarthquakeDecision(ELastNeonRegion Region, float Magnitude, bool bAftershock, bool bAdminCommand);
	void RegisterEvolutionDecision(int32 VariantIndex, const FString& QBRAINReason);
	void RegisterWorldEventDecision();

	FTimerHandle WorldClockTimer;
	FDateTime LastEvolutionDate;

	/** Portale zamknięte decyzją NEON-a (nazwa -> powód). */
	TMap<FName, FString> ClosedPortals;

	/** Regiony zawsze bezpieczne sejsmicznie (decyzja admina Marcusa). */
	static bool IsAlwaysSeismicSafe(ELastNeonRegion Region)
	{
		return Region == ELastNeonRegion::BielskoBiala || Region == ELastNeonRegion::Wroclaw;
	}

	/** Gracz ostatniego czynu — odbiorca zadania losu z odpowiedzi rdzenia. */
	TWeakObjectPtr<AActor> LastDeedPlayer;

	/** Najbliższe trzęsienie w tym regionie to komenda admina (księga). */
	bool bPendingAdminEarthquake = false;
	ELastNeonRegion PendingAdminEarthquakeRegion = ELastNeonRegion::BielskoBiala;
	FDateTime PendingAdminEarthquakeAt;
};
