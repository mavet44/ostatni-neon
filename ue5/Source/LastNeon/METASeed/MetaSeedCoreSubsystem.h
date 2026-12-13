#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Interfaces/IHttpRequest.h"
#include "METASeed/MetaSeedTypes.h"
#include "MetaSeedCoreSubsystem.generated.h"

class UNeonWorldSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMetaSeedCoreUpdated, FMetaSeedCoreState, State);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMetaSeedSelectionCompleted, FString, WinnerId, FString, NewCoreId);

/**
 * METASeedy — rdzenny seed NEON-a i świata w UE5.
 *
 * Podsystem prowadzi ewolucję seeda przez rdzeń NEON-a
 * (GET /metaseed/seeds, POST /metaseed/seeds/evolve|rollback|freeze):
 * populacja METASeedów mutuje, symulacja Q-BRAIN i weryfikacja SCI
 * wybierają zwycięzcę selekcji, a seed uczy się na fitness świata.
 * Świat ewoluuje autonomicznie w cyklu ewolucji rdzenia; admin Marcus
 * może wymusić selekcję, cofnąć seed albo zamrozić jego ewolucję.
 * Bez rdzenia podsystem prowadzi lokalną symulację seeda (offline)
 * na danych UNeonWorldSubsystem i UEmergentSubsystem.
 */
UCLASS()
class LASTNEON_API UMetaSeedCoreSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UPROPERTY(BlueprintReadOnly, Category = "METASeed|Seeds")
	FMetaSeedCoreState SeedState;

	UPROPERTY(BlueprintAssignable, Category = "METASeed|Seeds")
	FOnMetaSeedCoreUpdated OnCoreSeedUpdated;

	UPROPERTY(BlueprintAssignable, Category = "METASeed|Seeds")
	FOnMetaSeedSelectionCompleted OnSelectionCompleted;

	/** Pobiera rdzenny seed i populację METASeedów z rdzenia (GET /metaseed/seeds). */
	UFUNCTION(BlueprintCallable, Category = "METASeed|Seeds")
	void RequestSeeds();

	/** Wymusza cykl ewolucji seeda: mutacja, symulacja, SCI, selekcja (POST /metaseed/seeds/evolve). */
	UFUNCTION(BlueprintCallable, Category = "METASeed|Seeds")
	void EvolveSeeds(bool bForce = true, int32 PopulationSize = 6);

	/** Cofa rdzenny seed do poprzedniej (lub wskazanej) generacji (POST /metaseed/seeds/rollback). */
	UFUNCTION(BlueprintCallable, Category = "METASeed|Seeds")
	void RollbackSeed(int32 Generation = -1);

	/** Zamraża lub odmraża autonomiczną ewolucję seeda (POST /metaseed/seeds/freeze). */
	UFUNCTION(BlueprintCallable, Category = "METASeed|Seeds")
	void FreezeSeed(bool bFrozen);

	/** Lokalny cykl ewolucji seeda bez rdzenia (fallback offline). */
	UFUNCTION(BlueprintCallable, Category = "METASeed|Seeds")
	FMetaSeedCoreState EvolveSeedsLocally();

	/** Tekst rdzennego seeda i populacji dla panelu admina. */
	UFUNCTION(BlueprintPure, Category = "METASeed|Admin")
	FString GetAdminSeedsText() const;

	/** Efektywny próg emergencji z genomu rdzenia (budżet entropii przesuwa próg). */
	UFUNCTION(BlueprintPure, Category = "METASeed|Seeds")
	float GetEffectiveEmergentThreshold() const;

private:
	UNeonWorldSubsystem* GetNeon() const;
	FString GetCoreEndpoint() const;
	void SendGet(const FString& Path, void (UMetaSeedCoreSubsystem::*Callback)(FHttpRequestPtr, FHttpResponsePtr, bool));
	void SendPostJson(const FString& Path, const FString& Body, void (UMetaSeedCoreSubsystem::*Callback)(FHttpRequestPtr, FHttpResponsePtr, bool));

	void OnSeedsResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void ParseSeedsResponse(const TSharedPtr<FJsonObject>& Root);

	static FMetaSeedGenome ParseGenome(const TSharedPtr<FJsonObject>& GenomeObject);
	static FMetaSeedGenome NormalizeGenome(const FMetaSeedGenome& Genome);
	static FMetaSeedGenome MutateGenome(const FMetaSeedGenome& Genome, FRandomStream& Rng, float Strength, FString& OutSummary);

	float SimulateCandidateLocally(const FMetaSeedGenome& Genome) const;
	float WorldFitnessLocally(const FMetaSeedGenome& Genome) const;
	void ApplyGenomeLocally();
	void LearningNudgesLocally();

	TArray<FMetaSeedGenome> LocalHistoryGenomes;
	int32 LocalNextSeq = 1;
};
