#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Interfaces/IHttpRequest.h"
#include "METASeed/MetaSeedTypes.h"
#include "MetaSeedSubsystem.generated.h"

class UNeonWorldSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMetaSeedCycleCompleted, FMetaSeedCycleReport, Report);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMetaSeedPlanUpdated, FMetaSeedPlan, Plan);

/**
 * METASeed — klient architektury poznawczej NEON-a w UE5.
 *
 * Definicja Wiktora: „METASeed — sztuczny system poznawczy. Projekt
 * architektury cyfrowego mózgu obejmującego percepcję, pamięć, uczenie,
 * rozumowanie, planowanie, model świata i refleksję."
 *
 * Podsystem prowadzi cykl poznawczy NEON-a przez rdzeń (POST
 * /metaseed/cycle) i udostępnia adminowi Marcusowi stan warstw oraz
 * plan pokolenia. Bez rdzenia buduje lokalny raport zastępczy z danych
 * UNeonWorldSubsystem i UQBRAINSubsystem, oznaczony jako offline.
 */
UCLASS()
class LASTNEON_API UMetaSeedSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UPROPERTY(BlueprintReadOnly, Category = "METASeed")
	FMetaSeedCycleReport LastCycleReport;

	UPROPERTY(BlueprintReadOnly, Category = "METASeed")
	FMetaSeedPlan LastPlan;

	UPROPERTY(BlueprintReadOnly, Category = "METASeed")
	FMetaSeedWeights Weights;

	UPROPERTY(BlueprintReadOnly, Category = "METASeed")
	int32 CycleCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "METASeed")
	bool bLastCycleFromCore = false;

	UPROPERTY(BlueprintAssignable, Category = "METASeed")
	FOnMetaSeedCycleCompleted OnCycleCompleted;

	UPROPERTY(BlueprintAssignable, Category = "METASeed")
	FOnMetaSeedPlanUpdated OnPlanUpdated;

	/** Pełny cykl poznawczy: percepcja -> pamięć -> model świata -> rozumowanie -> plan -> refleksja -> uczenie. */
	UFUNCTION(BlueprintCallable, Category = "METASeed")
	void RunCognitiveCycle(int32 Generations = 5);

	/** Pobiera bieżący plan NEON-a z rdzenia (GET /metaseed/plan). */
	UFUNCTION(BlueprintCallable, Category = "METASeed")
	void RequestPlan();

	/** Pobiera stan warstw METASeed (GET /metaseed/state). */
	UFUNCTION(BlueprintCallable, Category = "METASeed")
	void RequestState();

	/** Tekst cyklu poznawczego dla panelu admina: warstwa po warstwie. */
	UFUNCTION(BlueprintPure, Category = "METASeed|Admin")
	FString GetAdminCycleText() const;

	/** Lokalna wersja cyklu bez rdzenia (fallback offline). */
	UFUNCTION(BlueprintCallable, Category = "METASeed")
	FMetaSeedCycleReport BuildLocalCycleReport();

private:
	UNeonWorldSubsystem* GetNeon() const;
	FString GetCoreEndpoint() const;
	void SendGet(const FString& Path, void (UMetaSeedSubsystem::*Callback)(FHttpRequestPtr, FHttpResponsePtr, bool));
	void SendPostJson(const FString& Path, const FString& Body, void (UMetaSeedSubsystem::*Callback)(FHttpRequestPtr, FHttpResponsePtr, bool));

	void OnCycleResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void OnPlanResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void OnStateResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);

	static FMetaSeedPlan ParsePlan(const TSharedPtr<FJsonObject>& PlanObject);
	static FMetaSeedWeights ParseWeights(const TSharedPtr<FJsonObject>& WeightsObject);
};
