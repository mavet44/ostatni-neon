#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LastNeonTypes.h"
#include "Emergent/EmergentTypes.h"
#include "Seismic/SeismicTypes.h"
#include "WeatherSubsystem.h"
#include "Interfaces/IHttpRequest.h"
#include "EmergentSubsystem.generated.h"

class UNeonWorldSubsystem;

/**
 * Warstwa emergentna NEON-a (UE5).
 *
 * Zachowania świata WYŁANIAJĄ SIĘ z interakcji systemów, zamiast być
 * skryptowane: reguły mnożą sygnały (pogoda × gatunki × karma ×
 * sejsmika × gospodarka × plotka), a gdy iloczyn przekracza próg,
 * rodzi się łańcuch emergentny (np. burza neonowa + silne stado +
 * noc = nocne polowania wilków). Łańcuchy wzmacniają się, gdy warunki
 * trwają, i wygasają, gdy znikają — zachowanie nie jest wpisane
 * w żaden skrypt, tylko wynika ze stanu świata.
 *
 * Integracja: NeonWorldSubsystem (regiony, gatunki, wydarzenie dnia,
 * głos NEON-a), WeatherSubsystem (burza/deszcz/mokrość), KarmaComponent
 * gracza, SeismicSubsystem (ostatnie wstrząsy), ReputationSubsystem
 * (nagrody/plotki). Konsumpcja: NeonWolfAIController (agresja),
 * MarketComponent (ceny), ReputationSubsystem (tempo plotek).
 *
 * Online: rdzeń NEON-a jest źródłem prawdy — podsystem pobiera
 * aktywne łańcuchy (GET /emergent) i prosi o ewaluację
 * (POST /emergent/evaluate), a rdzeń rejestruje je w księdze decyzji
 * (Algorithmic Responsibility) i weryfikuje przez SCI. Offline:
 * lokalna symulacja tych samych reguł.
 */
UCLASS()
class LASTNEON_API UEmergentSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Ewaluuje reguły emergencji teraz (ticker robi to okresowo). */
	UFUNCTION(BlueprintCallable, Category = "NEON|Emergent")
	void EvaluateEmergence();

	/** Aktywne łańcuchy emergentne (opcjonalnie tylko danego regionu). */
	UFUNCTION(BlueprintPure, Category = "NEON|Emergent")
	TArray<FEmergentChain> GetActiveChains() const { return ActiveChains; }

	UFUNCTION(BlueprintPure, Category = "NEON|Emergent")
	TArray<FEmergentChain> GetChainsForRegion(ELastNeonRegion Region) const;

	UFUNCTION(BlueprintPure, Category = "NEON|Emergent")
	float GetChainIntensity(const FString& RuleId, ELastNeonRegion Region) const;

	// --- Konsumowane przez inne systemy (zachowania bez skryptów) ---

	/** Mnożnik agresji wilków z łańcucha nocnych polowań (1.0 = brak). */
	UFUNCTION(BlueprintPure, Category = "NEON|Emergent")
	float GetWolfAggressionMultiplier(ELastNeonRegion Region) const;

	/** Mnożnik cen regionu z łańcuchów gospodarczych (0.6..2.2). */
	UFUNCTION(BlueprintPure, Category = "NEON|Emergent")
	float GetPriceMultiplier(ELastNeonRegion Region) const;

	/** Bonus regeneracji many z zakwitu świetlików runicznych. */
	UFUNCTION(BlueprintPure, Category = "NEON|Emergent")
	float GetManaRegenBonus(ELastNeonRegion Region) const;

	/** Mnożnik tempa plotek z kruczej poczty (globalny). */
	UFUNCTION(BlueprintPure, Category = "NEON|Emergent")
	float GetRumorSpeedMultiplier() const;

	/** Mnożnik lęku NPC z fali łowców nagród i konfliktów. */
	UFUNCTION(BlueprintPure, Category = "NEON|Emergent")
	float GetNpcFearMultiplier(ELastNeonRegion Region) const;

	/** Czy golemy regionu wstąpiły jako strażnicy po wstrząsie. */
	UFUNCTION(BlueprintPure, Category = "NEON|Emergent")
	bool AreGolemGuardiansActive(ELastNeonRegion Region) const;

	UPROPERTY(BlueprintAssignable, Category = "NEON|Emergent")
	FOnEmergentChainEmerged OnChainEmerged;

	UPROPERTY(BlueprintAssignable, Category = "NEON|Emergent")
	FOnEmergentChainExpired OnChainExpired;

	UPROPERTY(BlueprintAssignable, Category = "NEON|Emergent")
	FOnEmergentUpdated OnEmergentUpdated;

	/** Okres ewaluacji emergencji (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NEON|Emergent")
	float EvaluateIntervalSeconds = 30.0f;

	/** Próg narodzin łańcucha (iloczyn sygnałów). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NEON|Emergent")
	float EmergeThreshold = 0.35f;

private:
	FEmergentSignals CollectSignals(ELastNeonRegion Region) const;
	void EvaluateLocal();
	void AnnounceChain(const FEmergentChain& Chain) const;

	// --- Synchronizacja z rdzeniem NEON-a ---
	void RequestEmergentFromCore();
	void RequestCoreEvaluation();
	void OnEmergentResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	UNeonWorldSubsystem* GetNeonWorld() const;

	// --- Reakcje na wydarzenia innych systemów ---
	UFUNCTION()
	void HandleEarthquakeStarted(FSeismicEvent Event);
	UFUNCTION()
	void HandleWeatherChanged(ELastNeonWeather OldWeather, ELastNeonWeather NewWeather);

	bool TickEmergent(float DeltaTime);

	TArray<FEmergentChain> ActiveChains;

	/** Ostatnie wstrząsy per region (magnituda, czas gry) — sygnał sejsmiczny. */
	TMap<ELastNeonRegion, float> RecentQuakeMagnitude;
	TMap<ELastNeonRegion, double> RecentQuakeTime;

	FTimerHandle EvaluateTimer;
	bool bCoreRequestInFlight = false;
};
