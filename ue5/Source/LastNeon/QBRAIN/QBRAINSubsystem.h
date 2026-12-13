#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Interfaces/IHttpRequest.h"
#include "QBRAIN/QBRAINTypes.h"
#include "QBRAINSubsystem.generated.h"

class UNeonWorldSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnQBRAINProjectionUpdated, FQBRAINVariantProjection, RecommendedProjection);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnQBRAINForecastUpdated, FQBRAINForecast, Forecast);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnQBRAINDeedSimulationReady, FQBRAINDeedSimulation, Simulation);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnQBRAINAdminTimelineUpdated);

/**
 * Q-BRAIN 4D — klient modelu obliczeniowego NEON-a w UE5.
 *
 * Definicja Wiktora: „Q-BRAIN 4D — koncepcja przestrzennego modelu
 * obliczeniowego 3D/4D. Czas jest w nim zmienną obliczeniową, a nie
 * dowodem na fizyczne istnienie dodatkowego wymiaru przestrzennego.”
 *
 * Podsystem traktuje świat jako przestrzeń 3D powiązaną ze zmienną
 * czasu t: pobiera oś czasu i projekcje z rdzenia NEON-a, a bez rdzenia
 * prowadzi lokalną projekcję trendów. Wyniki zasilają decyzje NEON-a,
 * harmonogram sejsmiczny, pogodę oraz oś czasu admina Marcusa.
 */
UCLASS()
class LASTNEON_API UQBRAINSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Horyzont projekcji używany przez lokalne decyzje NEON-a. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Q-BRAIN 4D")
	int32 DefaultHorizonGenerations = 5;

	UPROPERTY(BlueprintReadOnly, Category = "Q-BRAIN 4D")
	TArray<FQBRAINVariantProjection> LastProjections;

	UPROPERTY(BlueprintReadOnly, Category = "Q-BRAIN 4D")
	EQBRAINVariant RecommendedVariant = EQBRAINVariant::Balanced;

	UPROPERTY(BlueprintReadOnly, Category = "Q-BRAIN 4D")
	FString LastDecisionReason;

	UPROPERTY(BlueprintReadOnly, Category = "Q-BRAIN 4D")
	FQBRAINForecast LastForecast;

	UPROPERTY(BlueprintReadOnly, Category = "Q-BRAIN 4D")
	FQBRAINDeedSimulation LastDeedSimulation;

	UPROPERTY(BlueprintReadOnly, Category = "Q-BRAIN 4D|Admin")
	TArray<FQBRAINAdminTimelinePoint> AdminTimelinePoints;

	UPROPERTY(BlueprintAssignable, Category = "Q-BRAIN 4D")
	FOnQBRAINProjectionUpdated OnProjectionUpdated;

	UPROPERTY(BlueprintAssignable, Category = "Q-BRAIN 4D")
	FOnQBRAINForecastUpdated OnForecastUpdated;

	UPROPERTY(BlueprintAssignable, Category = "Q-BRAIN 4D")
	FOnQBRAINDeedSimulationReady OnDeedSimulationReady;

	UPROPERTY(BlueprintAssignable, Category = "Q-BRAIN 4D|Admin")
	FOnQBRAINAdminTimelineUpdated OnAdminTimelineUpdated;

	/** Pobiera oś czasu świata z rdzenia; bez rdzenia buduje lokalny punkt bieżącego t. */
	UFUNCTION(BlueprintCallable, Category = "Q-BRAIN 4D")
	void RequestTimeline(int32 Limit = 80);

	/** Projekcja wariantów ewolucji na N pokoleń (rdzeń albo lokalny fallback). */
	UFUNCTION(BlueprintCallable, Category = "Q-BRAIN 4D")
	void RequestProjection(int32 Generations = 5);

	/** Prognoza regionów, sejsmiki, migracji i pogody. */
	UFUNCTION(BlueprintCallable, Category = "Q-BRAIN 4D")
	void RequestForecast(int32 HorizonGenerations = 5, int32 HorizonDays = 7);

	/** Symulacja konsekwencji czynu gracza przed decyzją NEON-a; nie rejestruje czynu. */
	UFUNCTION(BlueprintCallable, Category = "Q-BRAIN 4D")
	void SimulateDeed(const FString& PlayerName, ELastNeonDeed Deed, ELastNeonRegion Region, float CurrentMorality, int32 Generations = 5);

	/**
	 * Wybór wariantu lokalnej ewolucji na podstawie projekcji Q-BRAIN.
	 * Zwraca indeks zgodny z UNeonWorldSubsystem: 0 łagodny, 1 zrównoważony, 2 odważny.
	 */
	UFUNCTION(BlueprintCallable, Category = "Q-BRAIN 4D")
	int32 ChooseEvolutionVariantLocal(int32 Generations, FString& OutReason);

	/** Lokalna projekcja bez rdzenia; aktualizuje cache i delegaty. */
	UFUNCTION(BlueprintCallable, Category = "Q-BRAIN 4D")
	TArray<FQBRAINVariantProjection> BuildLocalProjection(int32 Generations = 5);

	/** Lokalna prognoza bez rdzenia; aktualizuje cache i delegaty. */
	UFUNCTION(BlueprintCallable, Category = "Q-BRAIN 4D")
	FQBRAINForecast BuildLocalForecast(int32 HorizonGenerations = 5, int32 HorizonDays = 7);

	/** Prognozowane prawdopodobieństwo dowolnego wstrząsu w regionie (0 dla regionów bezpiecznych). */
	UFUNCTION(BlueprintPure, Category = "Q-BRAIN 4D|Seismic")
	float GetSeismicQuakeProbability(ELastNeonRegion Region) const;

	/**
	 * Mnożnik harmonogramu sejsmicznego z prognozy Q-BRAIN.
	 * Nigdy nie włącza sejsmiki w regionie bezpiecznym — harmonogram
	 * nadal iteruje wyłącznie po regionach sejsmicznych NEON-a.
	 */
	UFUNCTION(BlueprintPure, Category = "Q-BRAIN 4D|Seismic")
	float GetSeismicScheduleMultiplier(ELastNeonRegion Region) const;

	/** Prognoza pogody Q-BRAIN; bAvailable=false oznacza brak cache prognozy. */
	UFUNCTION(BlueprintPure, Category = "Q-BRAIN 4D|Weather")
	FQBRAINWeatherForecast GetWeatherForecast() const { return LastForecast.Weather; }

	/** Tekst osi czasu dla HUD admina: przeszłość, bieżące t i projekcja. */
	UFUNCTION(BlueprintPure, Category = "Q-BRAIN 4D|Admin")
	FString GetAdminTimelineText() const;

	/** Odświeża lokalną oś czasu z bieżącego stanu NEON-a i ostatniej projekcji. */
	UFUNCTION(BlueprintCallable, Category = "Q-BRAIN 4D|Admin")
	void RefreshLocalAdminTimeline();

private:
	UNeonWorldSubsystem* GetNeon() const;
	FString GetCoreEndpoint() const;

	void SendGet(const FString& Path, void (UQBRAINSubsystem::*Callback)(FHttpRequestPtr, FHttpResponsePtr, bool));
	void SendPostJson(const FString& Path, const FString& Body, void (UQBRAINSubsystem::*Callback)(FHttpRequestPtr, FHttpResponsePtr, bool));

	void OnTimelineResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void OnProjectionResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void OnForecastResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void OnDeedSimulationResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);

	bool ParseProjectionJson(const FString& Json, TArray<FQBRAINVariantProjection>& OutProjections, EQBRAINVariant& OutRecommended, FString& OutReason) const;
	bool ParseForecastJson(const FString& Json, FQBRAINForecast& OutForecast) const;
	bool ParseDeedSimulationJson(const FString& Json, FQBRAINDeedSimulation& OutSimulation) const;
	bool ParseTimelineJson(const FString& Json, TArray<FQBRAINAdminTimelinePoint>& OutPoints) const;

	FQBRAINVariantProjection SimulateVariantLocal(
		EQBRAINVariant Variant,
		const TArray<FNeonSpeciesState>& StartSpecies,
		const TArray<FNeonRegionState>& StartRegions,
		int32 Generations,
		int32 StartGeneration,
		int32 BaseSeed) const;

	FQBRAINForecast BuildForecastFromProjection(
		const TArray<FQBRAINVariantProjection>& Projections,
		EQBRAINVariant Recommended,
		const FString& Reason,
		int32 HorizonGenerations,
		int32 HorizonDays,
		bool bFromCore) const;

	FQBRAINDeedSimulation SimulateDeedLocal(
		const FString& PlayerName,
		ELastNeonDeed Deed,
		ELastNeonRegion Region,
		float CurrentMorality,
		int32 Generations) const;

	static EQBRAINVariant VariantFromIndex(int32 Index);
	static int32 IndexFromVariant(EQBRAINVariant Variant);
	static float MutationScale(EQBRAINVariant Variant);
	static ELastNeonRegion RegionFromName(const FString& Name);
	static EFatePath FatePathFromName(const FString& Name);
	static FDateTime ParseDateTime(const FString& Text);
	static FNeonRegionState ParseRegionState(const TSharedPtr<FJsonObject>& Object);
	static FNeonSpeciesState ParseSpeciesState(const TSharedPtr<FJsonObject>& Object);

	int32 PendingProjectionGenerations = 5;
	int32 PendingForecastGenerations = 5;
	int32 PendingForecastDays = 7;
	FQBRAINDeedSimulation PendingDeedSimulation;
};
