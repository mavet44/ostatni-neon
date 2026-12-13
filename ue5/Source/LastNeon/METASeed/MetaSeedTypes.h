#pragma once

#include "CoreMinimal.h"
#include "LastNeonTypes.h"
#include "MetaSeedTypes.generated.h"

/**
 * Typy METASeed — architektury poznawczej NEON-a.
 *
 * Definicja Wiktora: „METASeed — sztuczny system poznawczy. Projekt
 * architektury cyfrowego mózgu obejmującego percepcję, pamięć, uczenie,
 * rozumowanie, planowanie, model świata i refleksję."
 *
 * METASeed orkiestruje moduły NEON-a (Q-BRAIN 4D, QPY SPATIAL,
 * Self-Critical Intelligence, ewolucja, reputacja) w jeden cykl
 * poznawczy. To architektura systemu poznawczego gry — nie twierdzenie
 * o świadomości ani AGI.
 */

UENUM(BlueprintType)
enum class EMetaSeedLayer : uint8
{
	Perception	UMETA(DisplayName = "Percepcja"),
	Memory		UMETA(DisplayName = "Pamięć"),
	Learning	UMETA(DisplayName = "Uczenie"),
	Reasoning	UMETA(DisplayName = "Rozumowanie"),
	Planning	UMETA(DisplayName = "Planowanie"),
	WorldModel	UMETA(DisplayName = "Model świata"),
	Reflection	UMETA(DisplayName = "Refleksja")
};

USTRUCT(BlueprintType)
struct FMetaSeedWeights
{
	GENERATED_BODY()

	/** Ostrożność wobec regionów sejsmicznych (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float SeismicCaution = 0.5f;

	/** Siła dostrajania fabuły do czynów graczy (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float StoryAdaptivity = 0.5f;

	/** Skłonność do odważnych wariantów ewolucji (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float EvolutionBoldness = 0.5f;

	/** Ufność wobec plotki względem świadków (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float ReputationTrust = 0.5f;
};

USTRUCT(BlueprintType)
struct FMetaSeedConclusion
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Subject;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Claim;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Confidence = 0.5f;

	/** Status refleksji SCI: verified / verified_with_critique / corrected / hypothesis. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString ReflectionStatus;
};

USTRUCT(BlueprintType)
struct FMetaSeedPlannedAction
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Type;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Id;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Region;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Player;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Reason;
};

USTRUCT(BlueprintType)
struct FMetaSeedPlan
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bAvailable = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 Generation = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FString> Goals;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString EvolutionVariant;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 EvolutionVariantIndex = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FMetaSeedPlannedAction> Actions;
};

USTRUCT(BlueprintType)
struct FMetaSeedCycleReport
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bAvailable = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 CycleId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 Generation = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 FreshObservations = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 EpisodicMemoryTotal = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FMetaSeedConclusion> Conclusions;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FMetaSeedPlan Plan;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 VerifiedClaims = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 CorrectedClaims = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 HypothesisClaims = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString SelfCritiqueSentence;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FMetaSeedWeights Weights;
};

/**
 * METASeedy — rdzenny seed NEON-a i świata oraz populacja seedów potomnych.
 *
 * Decyzja Wiktora (2026-12-13): „Metaseedy stwórz i seed meta rdzenny
 * neona i świata — on się uczy, a świat autonomicznie ewoluuje".
 * Genom rdzenia steruje emergencją, entropią, ewolucją gatunków,
 * wagami METASeed, progiem SCI i parametrami Q-BRAIN. Populacja
 * METASeedów mutuje, symulacja i weryfikacja SCI wybierają zwycięzcę
 * selekcji, a seed uczy się na mierzalnym fitness świata.
 * To obliczeniowy system ewolucji parametrów gry — nie świadomość.
 */

USTRUCT(BlueprintType)
struct FMetaSeedGenome
{
	GENERATED_BODY()

	/** Próg wyłonienia łańcucha emergentnego (0.20..0.60). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float EmergentChainThreshold = 0.35f;

	/** Próg podtrzymania łańcucha emergentnego (0.10..0.45). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float EmergentChainSustain = 0.22f;

	/** Zanikanie intensywności łańcucha bez sygnałów (0.60..0.95). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float EmergentChainDecay = 0.82f;

	/** Maks. nowych łańcuchów na ewaluację emergencji (2..12). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 EmergentMaxNewChains = 8;

	/** Budżet sztucznej entropii NEON-a: nowość i eksploracja (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float EntropyBudget = 0.5f;

	/** Docelowa entropia świata: równowaga porządku i chaosu (0.2..0.8). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float EntropyTarget = 0.5f;

	/** Skale mutacji ewolucji gatunków: łagodna / zrównoważona / odważna. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MutationScaleGentle = 0.04f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MutationScaleBalanced = 0.09f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MutationScaleBold = 0.18f;

	/** Hamulec lidera: mnożnik dodatniego dryfu lidera fitness (0.2..0.9). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float LeaderBrake = 0.45f;

	/** Bonus strażnika niszy dla słabych gatunków (0..0.06). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float NicheGuardBonus = 0.015f;

	/** Wagi METASeed z genomu (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float SeismicCaution = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float StoryAdaptivity = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float EvolutionBoldness = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float ReputationTrust = 0.5f;

	/** Próg pewności SCI dla twierdzeń używanych w decyzjach (0.4..0.85). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float SciConfidenceThreshold = 0.6f;

	/** Horyzont projekcji Q-BRAIN 4D w pokoleniach (3..10). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 QBRAINProjectionHorizon = 5;

	/** Próg ryzyka Q-BRAIN odrzucający warianty ewolucji (0.4..0.95). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float QBRAINRiskThreshold = 0.7f;
};

USTRUCT(BlueprintType)
struct FMetaSeedCandidate
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Id;

	/** elite_core_clone / mutation / random_immigrant. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Origin;

	/** candidate / selected / rejected. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Status;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FMetaSeedGenome Genome;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float SimulatedFitness = 0.0f;

	/** Werdykt SCI: supported / partially_supported / refuted. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString SciVerdict;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString SciClaimId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString MutationsSummary;
};

USTRUCT(BlueprintType)
struct FMetaSeedCoreState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bAvailable = false;

	/** Identyfikator rdzenia, np. CORE-G3. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString CoreId = TEXT("CORE-G0");

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 CoreGeneration = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FMetaSeedGenome Genome;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString GenomeHash;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float CoreFitness = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float WorldFitness = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bFrozen = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FMetaSeedCandidate> Population;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<int32> HistoryGenerations;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 EvolutionCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString LastSelectionWinnerId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString LastDecisionId;

	/** true, gdy stan pochodzi z rdzenia NEON-a; false = lokalna symulacja offline. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bFromCore = false;
};
