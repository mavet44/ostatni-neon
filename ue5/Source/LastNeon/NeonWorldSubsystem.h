#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "LastNeonTypes.h"
#include "Interfaces/IHttpRequest.h"
#include "NeonWorldSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWorldEvent, FNeonWorldEvent, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnNeonMessage, FString, Title, FString, Message);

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

	/** Zwraca zadanie losu dopasowane do ścieżki gracza. */
	UFUNCTION(BlueprintCallable, Category = "NEON")
	FLastNeonQuestState GetFateQuestForPlayer(float MoralityScore) const;

	/** Zadania wspólne — identyczne dla wszystkich graczy. */
	UFUNCTION(BlueprintCallable, Category = "NEON")
	TArray<FLastNeonQuestState> GetSharedQuests() const;

	/** Pełny cykl ewolucji świata (samokrytycyzm: 3 warianty, wybór najlepszego). */
	UFUNCTION(BlueprintCallable, Category = "NEON")
	void RunEvolutionCycle();

	UFUNCTION(BlueprintPure, Category = "NEON")
	FNeonRegionState GetRegionState(ELastNeonRegion Region) const;

	/** Aktywność sejsmiczna regionu 0-10 (0 = region bezpieczny sejsmicznie). */
	UFUNCTION(BlueprintPure, Category = "NEON|Seismic")
	int32 GetSeismicActivity(ELastNeonRegion Region) const;

	/** Czy region jest strefą sejsmiczną (tylko tam występują trzęsienia ziemi). */
	UFUNCTION(BlueprintPure, Category = "NEON|Seismic")
	bool IsSeismicRegion(ELastNeonRegion Region) const { return GetSeismicActivity(Region) > 0; }

	/** Regiony sejsmiczne świata (zawsze tylko część regionów: 1-3 z 5). */
	UFUNCTION(BlueprintPure, Category = "NEON|Seismic")
	TArray<ELastNeonRegion> GetSeismicRegions() const;

	/**
	 * NEON zapowiada trzęsienie ziemi: wydarzenie świata + głos NEON-a
	 * do graczy i admina. Wywołuje SeismicSubsystem przy wstrząsie.
	 */
	UFUNCTION(BlueprintCallable, Category = "NEON|Seismic")
	void AnnounceEarthquake(ELastNeonRegion Region, float Magnitude, bool bAftershock);

	/** Zgłasza trzęsienie do rdzenia NEON-a (POST /earthquake): rdzeń zmienia region. */
	UFUNCTION(BlueprintCallable, Category = "NEON|Seismic")
	void ReportEarthquakeToCore(ELastNeonRegion Region, float Magnitude);

private:
	void InitializeWorldState();
	void UpdateSunAndMoon();
	void GenerateDailyEvent();
	void SendDeedToCore(AActor* Player, ELastNeonDeed Deed, float MoralityScore);
	void OnDeedResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void RunLocalEvolutionCycle();
	void OnEvolveResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void RequestWorldStateFromCore();
	void OnEarthquakeReportResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	/** Przesuwa aktywność sejsmiczną między regionami (niezmiennik: 1-3 regiony sejsmiczne). */
	void ShiftSeismicActivity(FRandomStream& Stream);
	void OnCoreWorldStateResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	float ScoreEvolutionVariant(int32 VariantIndex, const FRandomStream& Stream) const;
	void ApplyEvolutionVariant(int32 VariantIndex, FRandomStream& Stream);

	FTimerHandle WorldClockTimer;
	FDateTime LastEvolutionDate;

	/** Gracz ostatniego czynu — odbiorca zadania losu z odpowiedzi rdzenia. */
	TWeakObjectPtr<AActor> LastDeedPlayer;
};
