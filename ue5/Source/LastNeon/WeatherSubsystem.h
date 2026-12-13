#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LastNeonTypes.h"
#include "QBRAIN/QBRAINTypes.h"
#include "QPY/QPYTypes.h"
#include "WeatherSubsystem.generated.h"

class UNiagaraSystem;
class ALastNeonCharacter;
class UQBRAINSubsystem;
class USpatialProgramSubsystem;

/** Pogoda Meta Universum. Zmieniana raz na dzień gry (deterministycznie z daty). */
UENUM(BlueprintType)
enum class ELastNeonWeather : uint8
{
	Clear		UMETA(DisplayName = "Bezchmurnie"),
	Rain		UMETA(DisplayName = "Deszcz"),
	Snow		UMETA(DisplayName = "Śnieg"),
	NeonStorm	UMETA(DisplayName = "Burza neonowa")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnWeatherChanged, ELastNeonWeather, OldWeather, ELastNeonWeather, NewWeather);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWetnessChanged, float, Wetness);

/**
 * Podsystem pogody Last Neon.
 *
 * Czwarty wymiar (prawdziwy zegar) rządzi też pogodą: pora roku i doba
 * wynikają z prawdziwej daty gracza. Pogoda losowana jest deterministycznie
 * raz na dzień gry (seed z daty, jak wydarzenie NEON-a), ale wydarzenie dnia
 * „Burza neonowa" wymusza burzę neonową niezależnie od losowania.
 *
 * Temperatura regionu zależy od pory roku, regionu, stanu regionu NEON-a
 * (neon grzeje, roślinność chłodzi), pory doby i samej pogody.
 *
 * Wizja artystyczna Wiktora — cyfrowy świat natury, deszczu i wody:
 * pogoda deszczowa DOMINUJE (jak w Q-BRAIN rdzenia), powierzchnie są
 * mokre (odbicia, kałuże — parametr Wetness dla materiałów), nad wodą
 * archipelagu stoi mgła, a woda jest żywiołem przewodnim: morze,
 * rzeki, jeziora i wodospady; gracz pływa i nurkuje, moknie i marznie.
 *
 * Efekty wizualne: opcjonalne systemy Niagara spawnowane okresowo przy graczu
 * (krople deszczu, pluski kałuż). Assety FX przypisuje się na podklasie
 * Blueprint tego podsystemu albo w konfiguracji — bez assetów system
 * działa czysto logicznie.
 */
UCLASS()
class LASTNEON_API UWeatherSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UPROPERTY(BlueprintReadOnly, Category = "Weather")
	ELastNeonWeather CurrentWeather = ELastNeonWeather::Clear;

	/** Region, w którym przebywa gracz (ustawia GameMode przy spawnie). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather")
	ELastNeonRegion PlayerRegion = ELastNeonRegion::BielskoBiala;

	UPROPERTY(BlueprintAssignable, Category = "Weather")
	FOnWeatherChanged OnWeatherChanged;

	// --- Opcjonalne efekty Niagara (przypisywane w Blueprint/konfiguracji) ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|FX")
	TObjectPtr<UNiagaraSystem> RainFX;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|FX")
	TObjectPtr<UNiagaraSystem> SnowFX;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|FX")
	TObjectPtr<UNiagaraSystem> StormFX;

	/** Pluski kropli na mokrych powierzchniach (kałuże). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|FX")
	TObjectPtr<UNiagaraSystem> SplashFX;

	UPROPERTY(BlueprintAssignable, Category = "Weather")
	FOnWetnessChanged OnWetnessChanged;

	UFUNCTION(BlueprintPure, Category = "Weather")
	ELastNeonWeather GetWeather() const { return CurrentWeather; }

	UFUNCTION(BlueprintPure, Category = "Weather")
	bool IsRaining() const { return CurrentWeather == ELastNeonWeather::Rain; }

	/** Temperatura w °C dla regionu (pora roku + region + NEON + doba + pogoda). */
	UFUNCTION(BlueprintPure, Category = "Weather")
	float GetTemperature(ELastNeonRegion Region) const;

	/** Temperatura w regionie gracza. */
	UFUNCTION(BlueprintPure, Category = "Weather")
	float GetCurrentTemperature() const { return GetTemperature(PlayerRegion); }

	/**
	 * Mnożnik regeneracji many: burza neonowa 1.5, wydarzenie
	 * „Anomalia magiczna" 1.3, inaczej 1.0.
	 */
	UFUNCTION(BlueprintPure, Category = "Weather")
	float GetManaRegenMultiplier() const;

	/**
	 * Mnożnik aktywności/agresji stworzeń z pogody:
	 * burza neonowa pobudza (1.4), deszcz i śnieg uspokajają.
	 */
	UFUNCTION(BlueprintPure, Category = "Weather")
	float GetCreatureActivityMultiplier() const;

	/** Mokrość świata 0..1: rośnie w deszczu, schnie bezchmurnie (materiały: odbicia/kałuże). */
	UFUNCTION(BlueprintPure, Category = "Weather|Water")
	float GetWetness() const { return Wetness; }

	/** Gęstość mgły 0..1: deszcz + bliskość wody archipelagu (morze, jeziora). */
	UFUNCTION(BlueprintPure, Category = "Weather|Water")
	float GetFogDensity() const { return FogDensity; }

	/** Mokrość gracza 0..1 (deszcz, pływanie, nurkowanie); mokry gracz marznie. */
	UFUNCTION(BlueprintPure, Category = "Weather|Water")
	float GetPlayerWetness() const { return PlayerWetness; }

	/** Czy gracz jest w wodzie (morze archipelagu albo płytka woda regionu). */
	UFUNCTION(BlueprintPure, Category = "Weather|Water")
	bool IsPlayerInWater(ALastNeonCharacter* Player) const;

	/** Wymusza pogodę (NEON, debug, zadania). Broadcastuje OnWeatherChanged. */
	UFUNCTION(BlueprintCallable, Category = "Weather")
	void SetWeather(ELastNeonWeather NewWeather);

	/** Ponowne losowanie pogody dnia (np. po zmianie daty). */
	UFUNCTION(BlueprintCallable, Category = "Weather")
	void RefreshDailyWeather();

	/**
	 * Wpływ pogody na gracza, wywoływany okresowo (co 5 s):
	 * mróz zużywa energię (a bez energii zdrowie), burza neonowa
	 * wzmacnia regenerację many.
	 */
	UFUNCTION(BlueprintCallable, Category = "Weather")
	void ApplyWeatherToPlayer(ALastNeonCharacter* Player);

private:
	/** Deterministyczny wybór pogody dnia (seed z daty + pora roku). */
	ELastNeonWeather ComputeDailyWeather() const;

	/** Czy wydarzenie dnia NEON-a wymusza burzę neonową. */
	bool IsNeonStormForcedByEvent() const;

	UQBRAINSubsystem* GetQBRAIN() const;
	USpatialProgramSubsystem* GetQPY() const;

	UFUNCTION()
	void HandleQBRAINForecastUpdated(FQBRAINForecast Forecast);

	UFUNCTION()
	void HandleQPYEvaluationUpdated(FQPYEvaluation Evaluation);

	void WeatherTick();
	void SpawnWeatherFX(ALastNeonCharacter* Player);

	FTimerHandle WeatherTimer;
	FDateTime LastWeatherDate;

	/** Mokrość świata 0..1 (deszcz dominuje: świat rzadko wysycha do zera). */
	float Wetness = 0.35f;

	/** Gęstość mgły nad wodą 0..1. */
	float FogDensity = 0.0f;

	/** Mokrość gracza 0..1. */
	float PlayerWetness = 0.0f;

	/** Bazowa prędkość chodzenia gracza (pływanie ją skaluje). */
	float BaseWalkSpeed = 0.0f;

	/** Aktualizuje mokrość, mgłę i stan wody gracza (tick pogodowy co 5 s). */
	void UpdateWaterState(ALastNeonCharacter* Player);
};
