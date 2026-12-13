#pragma once

#include "CoreMinimal.h"
#include "LastNeonTypes.h"
#include "QBRAINTypes.generated.h"

/**
 * Typy Q-BRAIN 4D — przestrzennego modelu obliczeniowego 3D/4D NEON-a.
 *
 * Definicja Wiktora: „Q-BRAIN 4D — koncepcja przestrzennego modelu
 * obliczeniowego 3D/4D. Czas jest w nim zmienną obliczeniową, a nie
 * dowodem na fizyczne istnienie dodatkowego wymiaru przestrzennego.”
 *
 * W UE5 „4D” oznacza przestrzeń 3D powiązaną ze zmienną czasu t:
 * historią stanów, bieżącym stanem oraz projekcjami przyszłości.
 */

UENUM(BlueprintType)
enum class EQBRAINVariant : uint8
{
	Gentle		UMETA(DisplayName = "Łagodny"),
	Balanced	UMETA(DisplayName = "Zrównoważony"),
	Bold		UMETA(DisplayName = "Odważny")
};

USTRUCT(BlueprintType)
struct FQBRAINTimePoint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 Generation = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FDateTime Timestamp;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 OffsetGenerations = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bProjection = false;
};

USTRUCT(BlueprintType)
struct FQBRAINProjectionPoint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FQBRAINTimePoint Time;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MeanFitness = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MinFitness = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float LeaderGap = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float AverageDanger = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float SeismicHomeRisk = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Instability = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Risk = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Utility = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Uncertainty = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString EventTitle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ELastNeonRegion EventRegion = ELastNeonRegion::BielskoBiala;
};

USTRUCT(BlueprintType)
struct FQBRAINVariantProjection
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EQBRAINVariant Variant = EQBRAINVariant::Balanced;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float DecisionScore = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MaxRisk = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float TerminalRisk = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MinFitness = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float AverageUncertainty = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bRejected = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FString> Risks;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FQBRAINProjectionPoint> Points;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FNeonSpeciesState> FinalSpecies;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FNeonRegionState> FinalRegions;
};

USTRUCT(BlueprintType)
struct FQBRAINRegionForecast
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ELastNeonRegion Region = ELastNeonRegion::BielskoBiala;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FNeonRegionState Current;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FNeonRegionState Projected;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float NeonTrendPerGeneration = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MagicTrendPerGeneration = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float DangerTrendPerGeneration = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float VegetationTrendPerGeneration = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float SeismicTrendPerGeneration = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bSeismicRegion = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bAlwaysSafe = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float ProbabilityAnyQuake = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float ProbabilityStrongQuake = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float ExpectedMagnitude = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString RiskLevel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float TemperatureCurrentC = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float TemperatureProjectedC = 0.0f;
};

USTRUCT(BlueprintType)
struct FQBRAINWeatherForecast
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float ClearProbability = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float RainProbability = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float SnowProbability = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float NeonStormProbability = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString DominantWeather = TEXT("Clear");

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bAvailable = false;
};

USTRUCT(BlueprintType)
struct FQBRAINSpeciesMigrationForecast
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Species;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ELastNeonRegion InferredCurrentRegion = ELastNeonRegion::BielskoBiala;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ELastNeonRegion ProjectedRegion = ELastNeonRegion::BielskoBiala;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MovementLikelihood = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float FitnessBefore = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float FitnessProjected = 1.0f;
};

USTRUCT(BlueprintType)
struct FQBRAINForecast
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bAvailable = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bFromCore = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 CurrentGeneration = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 HorizonGenerations = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 HorizonDays = 7;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EQBRAINVariant RecommendedVariant = EQBRAINVariant::Balanced;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString DecisionReason;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FQBRAINRegionForecast> Regions;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FQBRAINSpeciesMigrationForecast> SpeciesMigrations;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FQBRAINWeatherForecast Weather;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float AverageUncertainty = 0.0f;
};

USTRUCT(BlueprintType)
struct FQBRAINDeedSimulation
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bAvailable = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bFromCore = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Player;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ELastNeonDeed Deed = ELastNeonDeed::HelpedSurvivor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ELastNeonRegion Region = ELastNeonRegion::BielskoBiala;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float DeedWeight = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MoralityBefore = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MoralityAfter = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EFatePath FatePathBefore = EFatePath::Neutral;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EFatePath FatePathAfter = EFatePath::Neutral;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bPathChanged = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MarketPriceMultiplierAfter = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float CreatureAggressionMultiplierAfter = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName FateQuestId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float RiskDelta = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float DecisionScoreDelta = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString NeonRecommendation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString NeonRecommendationText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bSimulationOnly = true;
};

USTRUCT(BlueprintType)
struct FQBRAINAdminTimelinePoint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FQBRAINTimePoint Time;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Kind;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Label;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Detail;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Risk = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Uncertainty = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bCompleteSnapshot = false;
};

UENUM(BlueprintType)
enum class EQBRAINBackendVariant : uint8
{
	ClassicalC UMETA(DisplayName = "Q-BRAIN C"),
	QuantumQ UMETA(DisplayName = "Q-BRAIN Q"),
	HybridH UMETA(DisplayName = "Q-BRAIN H")
};

USTRUCT(BlueprintType)
struct FQBRAINBackendStatus
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EQBRAINBackendVariant ImplementedVariant = EQBRAINBackendVariant::ClassicalC;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bQuantumHardwareAvailable = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bQuantumAdvantageDemonstrated = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString DelegationPolicy;
};

USTRUCT(BlueprintType)
struct FQBRAINEntropyStatus
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float ObservedEntropy = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float EffectiveEntropy = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float TargetEntropy = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Mode = TEXT("maintain_balance");

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float ScenarioTemperature = 1.0f;
};

USTRUCT(BlueprintType)
struct FQBRAINPlanckScale
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float VirtualPlanckLengthMeters = 0.001f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 VirtualPlanckPerMeter = 1000;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float WorldCellMeters = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 PlanckStepsPerGeneration = 1024;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString DefaultLod = TEXT("microcell");
};

USTRUCT(BlueprintType)
struct FQBRAINDualClock
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 Generation = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float SecondsOfDay = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int64 Atto = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 ExecutedSteps = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 SkippedSteps = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString ExecutionMode = TEXT("atto");
};

USTRUCT(BlueprintType)
struct FQBRAINQPYControlStatus
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString ActionGate = TEXT("allow_action");

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float ScenarioTemperature = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float UncertaintyModifier = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float RiskPenalty = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 ObjectCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 LinkCount = 0;
};

USTRUCT(BlueprintType)
struct FQBRAINVisualizationSummary
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 SphereNeurons = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 SphereConnections = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 InputStreams = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 OutputStreams = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 QPYObjects = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 PlanckGridNodes = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString PaletteNeonBlue = TEXT("#39c2ff");

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString PaletteGold = TEXT("#ffb347");

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString PaletteBackgroundDark = TEXT("#04101f");
};
