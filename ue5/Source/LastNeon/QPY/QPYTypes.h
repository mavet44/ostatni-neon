#pragma once

#include "CoreMinimal.h"
#include "LastNeonTypes.h"
#include "QBRAIN/QBRAINTypes.h"
#include "QPYTypes.generated.h"

/**
 * Typy QPY SPATIAL — przestrzennej warstwy programowania NEON-a.
 *
 * Definicja Wiktora: „QPY SPATIAL — koncepcja programowania przestrzennego,
 * w którym algorytmy i polecenia są rozmieszczane geometrycznie, zamiast
 * występować wyłącznie jako liniowy tekst."
 *
 * W UE5 węzeł QPY ma pozycję w świecie (cm), region, pole wpływu oraz
 * czwartą współrzędną z Q-BRAIN 4D: czas t (pokolenie, godzina,
 * horyzont projekcji i prognoza). Krawędzie są ścieżkami przepływu
 * danych i decyzji w przestrzeni świata.
 *
 * WIZJA ARTYSTYCZNA WIKTORA — KOD JAK WZORY ATOMÓW: program QPY jest
 * molekułą, węzeł atomem (jądro polecenia + orbity elektronów), pole
 * wpływu chmurą elektronową atomu, a krawędź wiązaniem molekularnym
 * (pojedynczym, podwójnym albo potrójnym). Panele NEON-a pokazują
 * orbitale i siatki molekularne; UI pozostaje przezroczyste
 * monochromatyczne, z atomowymi ornamentami.
 */

UENUM(BlueprintType)
enum class EQPYNodeType : uint8
{
	Sensor		UMETA(DisplayName = "Sensor"),
	Field		UMETA(DisplayName = "Pole wpływu"),
	Rule		UMETA(DisplayName = "Reguła"),
	Gate		UMETA(DisplayName = "Bramka decyzyjna"),
	Action		UMETA(DisplayName = "Akcja"),
	Path		UMETA(DisplayName = "Ścieżka"),
	Forecast	UMETA(DisplayName = "Prognoza"),
	Memory		UMETA(DisplayName = "Pamięć"),
	Quest		UMETA(DisplayName = "Zadanie"),
	SafetyGuard	UMETA(DisplayName = "Pole ochronne")
};

UENUM(BlueprintType)
enum class EQPYDomain : uint8
{
	Seismic		UMETA(DisplayName = "Sejsmika"),
	Migration	UMETA(DisplayName = "Migracja stworzeń"),
	Fate		UMETA(DisplayName = "Los i zadania"),
	Weather		UMETA(DisplayName = "Pogoda"),
	QBRAINTime	UMETA(DisplayName = "Czas Q-BRAIN"),
	Evolution	UMETA(DisplayName = "Ewolucja"),
	Portal		UMETA(DisplayName = "Portale"),
	Admin		UMETA(DisplayName = "Admin"),
	Generic		UMETA(DisplayName = "Ogólny")
};

UENUM(BlueprintType)
enum class EQPYFieldShape : uint8
{
	Sphere			UMETA(DisplayName = "Kula"),
	Cylinder		UMETA(DisplayName = "Walec"),
	Box				UMETA(DisplayName = "Prostopadłościan"),
	PathCorridor	UMETA(DisplayName = "Korytarz ścieżki")
};

/** Rząd wiązania molekularnego krawędzi QPY (kod jak wzory atomów). */
UENUM(BlueprintType)
enum class EAtomBondOrder : uint8
{
	Single	UMETA(DisplayName = "Wiązanie pojedyncze"),
	Double	UMETA(DisplayName = "Wiązanie podwójne"),
	Triple	UMETA(DisplayName = "Wiązanie potrójne")
};

/**
 * Atomowa wizualizacja węzła QPY: węzeł = atom, jądro = polecenie,
 * orbity = powłoki elektronowe, pole wpływu = chmura elektronowa.
 */
USTRUCT(BlueprintType)
struct FQPYAtomVisual
{
	GENERATED_BODY()

	/** Liczba powłok elektronowych (orbit) atomu-węzła (1..3). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 ElectronShells = 2;

	/** Elektronów na powłoce (małe kule na orbitach). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 ElectronsPerShell = 3;

	/** Promień pierwszej orbity (cm); kolejne rosną o 45%. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float OrbitRadiusCm = 260.0f;

	/** Prędkość obrotu elektronów (stopnie/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float OrbitSpeedDegPerSec = 55.0f;

	/** Pulsowanie chmury elektronowej (pole wpływu) 0..1. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float CloudPulse = 0.06f;
};

UENUM(BlueprintType)
enum class EQPYEdgeType : uint8
{
	DataFlow		UMETA(DisplayName = "Przepływ danych"),
	DecisionFlow	UMETA(DisplayName = "Przepływ decyzji"),
	Path			UMETA(DisplayName = "Ścieżka przestrzenna"),
	Inhibits		UMETA(DisplayName = "Hamowanie"),
	Amplifies		UMETA(DisplayName = "Wzmocnienie"),
	Triggers		UMETA(DisplayName = "Wyzwolenie"),
	Requires		UMETA(DisplayName = "Wymaganie")
};

/** Rząd wiązania molekularnego dla typu krawędzi QPY. */
inline EAtomBondOrder GetBondOrderForEdgeType(EQPYEdgeType Type)
{
	switch (Type)
	{
	case EQPYEdgeType::Triggers:
	case EQPYEdgeType::Requires:		return EAtomBondOrder::Triple;
	case EQPYEdgeType::DecisionFlow:
	case EQPYEdgeType::Amplifies:	return EAtomBondOrder::Double;
	case EQPYEdgeType::DataFlow:
	case EQPYEdgeType::Path:
	case EQPYEdgeType::Inhibits:
	default:						return EAtomBondOrder::Single;
	}
}

/** Liczba linii wiązania (1/2/3) do wizualizacji krawędzi. */
inline int32 GetBondLineCount(EAtomBondOrder Order)
{
	switch (Order)
	{
	case EAtomBondOrder::Double:	return 2;
	case EAtomBondOrder::Triple:	return 3;
	default:						return 1;
	}
}

USTRUCT(BlueprintType)
struct FQPYTimeWindow
{
	GENERATED_BODY()

	/** -1 = brak dolnej granicy pokolenia. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 GenerationFrom = -1;

	/** -1 = brak górnej granicy pokolenia. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 GenerationTo = -1;

	/** -1 = brak okna godzinowego. Okno może przechodzić przez północ. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float HourFrom = -1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float HourTo = -1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 ProjectionHorizonGenerations = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bRequiresQBRAINForecast = false;
};

USTRUCT(BlueprintType)
struct FQPYNode
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName Id = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName ProgramId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Name;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EQPYNodeType Type = EQPYNodeType::Rule;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EQPYDomain Domain = EQPYDomain::Generic;

	/** Pozycja węzła w świecie UE (cm). Serwer QPY używa metrów. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FVector PositionCm = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ELastNeonRegion Region = ELastNeonRegion::BielskoBiala;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float FieldRadiusCm = 50000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EQPYFieldShape FieldShape = EQPYFieldShape::Cylinder;

	/** Atomowa wizualizacja węzła (jądro + orbity + chmura elektronowa). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FQPYAtomVisual AtomVisual;

	/** Punkty ścieżki dla węzłów Path / PathCorridor (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FVector> WaypointsCm;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 Priority = 50;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bEnabled = true;

	/** Polecenie systemowe, np. ForbidSeismicDestruction albo OfferQuest. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Command;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName QuestId = NAME_None;

	/** Clear / Rain / Snow / NeonStorm dla domeny Weather. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString WeatherName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString SpeciesName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Weight = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float RiskModifier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bHasFatePath = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EFatePath FatePath = EFatePath::Neutral;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bDestructive = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bSafetyGuard = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FQPYTimeWindow TimeWindow;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<FName, float> NumericParameters;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<FName, FString> TextParameters;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Source = TEXT("NEON");
};

USTRUCT(BlueprintType)
struct FQPYEdge
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName Id = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName ProgramId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName FromNode = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName ToNode = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EQPYEdgeType Type = EQPYEdgeType::DecisionFlow;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Weight = 1.0f;

	/** Opcjonalne punkty pośrednie krawędzi (cm); puste = linia prosta. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FVector> WaypointsCm;
};

USTRUCT(BlueprintType)
struct FQPYProgram
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName Id = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Name;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EQPYDomain Domain = EQPYDomain::Generic;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bEnabled = true;
};

USTRUCT(BlueprintType)
struct FQPYConflict
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName Id = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Kind;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Severity;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FName> NodeIds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Recommendation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Resolution;
};

USTRUCT(BlueprintType)
struct FQPYCommand
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName NodeId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EQPYDomain Domain = EQPYDomain::Generic;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Command;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ELastNeonRegion Region = ELastNeonRegion::BielskoBiala;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Strength = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Signal = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName QuestId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString WeatherName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString SpeciesName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Weight = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float RiskModifier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FVector> WaypointsCm;
};

USTRUCT(BlueprintType)
struct FQPYQBRAINTimeContext
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 Generation = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Hour = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 HorizonGenerations = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bForecastAvailable = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float SeismicProbability = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float StrongQuakeProbability = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FQBRAINWeatherForecast WeatherForecast;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString RecommendedVariant;
};

USTRUCT(BlueprintType)
struct FQPYEvaluationContext
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString PlayerName = TEXT("Marcus");

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bHasDeed = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ELastNeonDeed Deed = ELastNeonDeed::HelpedSurvivor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Morality = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EFatePath FatePath = EFatePath::Neutral;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bSeismicEvent = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Magnitude = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString SpeciesName;
};

USTRUCT(BlueprintType)
struct FQPYEvaluation
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bAvailable = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bFromCore = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FVector PositionCm = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ELastNeonRegion Region = ELastNeonRegion::BielskoBiala;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FQPYQBRAINTimeContext TimeContext;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FName> ActiveNodeIds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FQPYCommand> Commands;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FName> QuestIds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float SeismicRiskModifier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bSeismicDestructionAllowed = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<FName, float> WeatherWeights;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FQPYCommand> MigrationRoutes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FQPYConflict> Conflicts;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Summary;
};
