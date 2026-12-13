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
