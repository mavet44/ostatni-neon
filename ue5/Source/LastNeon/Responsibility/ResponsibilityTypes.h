#pragma once

#include "CoreMinimal.h"
#include "ResponsibilityTypes.generated.h"

/**
 * Typy systemu Algorithmic Responsibility — księgi decyzji NEON-a.
 *
 * Definicja Wiktora: „Algorithmic Responsibility — system
 * odpowiedzialności algorytmicznej: śledzenie decyzji, przesłanek,
 * skutków i błędów."
 *
 * Każda istotna decyzja NEON-a (ewolucja, wydarzenie świata, zadanie
 * losu, trzęsienie ziemi, zamknięcie portalu, korekta algorytmu, plan
 * METASeed, komenda admina) trafia do księgi jako wpis z przesłankami
 * (twierdzenia SCI, projekcja Q-BRAIN 4D, odniesienia do danych),
 * oczekiwanymi skutkami oraz stanem bazowym świata. Po upływie
 * horyzontu decyzja jest ewaluowana: rzeczywiste skutki porównuje się
 * z oczekiwanymi, a rozbieżności klasyfikuje jako błędy
 * (przesłanka / projekcja / wykonanie / zdarzenie losowe) i koryguje.
 * Wpisy łączy łańcuch hashy (prev_hash -> entry_hash), więc księga
 * jest audytowalna przez admina Marcusa.
 *
 * Księga żyje w rdzeniu NEON-a (serwer, endpointy /responsibility/*);
 * te typy są jej lustrem w UE5 oraz formatem lokalnej księgi offline.
 */

/** Rodzaj decyzji zapisywanej w księdze odpowiedzialności. */
UENUM(BlueprintType)
enum class EDecisionType : uint8
{
	Evolution			UMETA(DisplayName = "Ewolucja"),
	WorldEvent			UMETA(DisplayName = "Wydarzenie świata"),
	FateQuest			UMETA(DisplayName = "Zadanie losu"),
	Earthquake			UMETA(DisplayName = "Trzęsienie ziemi"),
	PortalClosure		UMETA(DisplayName = "Zamknięcie portalu"),
	AlgorithmCorrection	UMETA(DisplayName = "Korekta algorytmu"),
	MetaseedPlan		UMETA(DisplayName = "Plan METASeed"),
	AdminCommand		UMETA(DisplayName = "Komenda admina"),
	GameReport			UMETA(DisplayName = "Raport gry")
};

/** Źródło decyzji: kto ją podjął / zgłosił do księgi. */
UENUM(BlueprintType)
enum class EDecisionSource : uint8
{
	/** NEON podjął decyzję autonomicznie (rdzeń albo symulacja lokalna). */
	NeonAutonomous	UMETA(DisplayName = "NEON (autonomicznie)"),
	/** Decyzja wynika z komendy admina Marcusa. */
	AdminCommand	UMETA(DisplayName = "Admin Marcus"),
	/** Gra zgłosiła decyzję własnego systemu (raport wykonania). */
	GameReport		UMETA(DisplayName = "Raport gry")
};

/** Status wpisu księgi w cyklu odpowiedzialności. */
UENUM(BlueprintType)
enum class EDecisionStatus : uint8
{
	/** Zapisana, oczekuje na ewaluację po horyzoncie. */
	Pending			UMETA(DisplayName = "Oczekuje ewaluacji"),
	/** Skutki zgodne z oczekiwaniami (w tolerancji). */
	Evaluated		UMETA(DisplayName = "Ewaluowana"),
	/** Wykryto rozbieżność skutków — błąd zaklasyfikowany. */
	ErrorDetected	UMETA(DisplayName = "Wykryto błąd"),
	/** Błąd skorygowany (korekta zastosowana / przyjęta). */
	Corrected		UMETA(DisplayName = "Skorygowana")
};

/** Klasa błędu decyzji wykrytego przy ewaluacji. */
UENUM(BlueprintType)
enum class EDecisionErrorClass : uint8
{
	None			UMETA(DisplayName = "Brak błędu"),
	/** Przesłanka (twierdzenie SCI / dane) była błędna lub słaba. */
	PremiseError	UMETA(DisplayName = "Błąd przesłanki"),
	/** Projekcja Q-BRAIN 4D minęła się z rzeczywistością. */
	ProjectionError	UMETA(DisplayName = "Błąd projekcji"),
	/** Decyzja poprawna, ale wykonanie w świecie zawiodło. */
	ExecutionError	UMETA(DisplayName = "Błąd wykonania"),
	/** Rozbieżność spowodowana zdarzeniem losowym spoza modelu. */
	RandomEvent		UMETA(DisplayName = "Zdarzenie losowe")
};

/**
 * Przesłanka decyzji: jedno twierdzenie SCI (Self-Critical
 * Intelligence) wraz z pewnością i dowodem. Księga przechowuje
 * przesłanki, by przy błędzie było wiadomo, na czym NEON się oparł.
 */
USTRUCT(BlueprintType)
struct FDecisionPremise
{
	GENERATED_BODY()

	/** Treść twierdzenia SCI (np. „gatunek X jest zagrożony"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString SciClaim;

	/** Pewność twierdzenia 0..1 po krytyce SCI. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Confidence = 0.5f;

	/** Dowód / uzasadnienie (dane świata, projekcja, historia). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Evidence;

	/** Opcjonalny identyfikator twierdzenia w rejestrze SCI rdzenia. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString ClaimId;
};

/**
 * Oczekiwany skutek decyzji dla jednej metryki świata.
 * Ewaluacja porównuje wartość rzeczywistą z ExpectedValue
 * w granicach Tolerance (albo deltę względem Baseline).
 */
USTRUCT(BlueprintType)
struct FExpectedEffect
{
	GENERATED_BODY()

	/** Nazwa metryki (np. mean_fitness, avg_danger, danger:Krakow). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Metric;

	/** Oczekiwana zmiana metryki względem stanu bazowego. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float ExpectedDelta = 0.0f;

	/** Oczekiwana wartość bezwzględna metryki po horyzoncie. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float ExpectedValue = 0.0f;

	/** Czy ExpectedValue podano wprost (false = licz z Baseline+Delta). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bHasExpectedValue = false;

	/** Dopuszczalne odchylenie |rzeczywista - oczekiwana|. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Tolerance = 0.1f;
};

/** Rzeczywisty skutek decyzji zmierzony przy ewaluacji. */
USTRUCT(BlueprintType)
struct FActualEffect
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Metric;

	/** Zmiana względem Baseline (rzeczywista - bazowa). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float ActualDelta = 0.0f;

	/** Wartość metryki zmierzona przy ewaluacji. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float ActualValue = 0.0f;

	/** Błąd bezwzględny |rzeczywista - oczekiwana|. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float AbsError = 0.0f;

	/** Czy skutek mieści się w tolerancji oczekiwania. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bWithinTolerance = false;
};

/** Błąd decyzji wykryty przy ewaluacji (klasa, waga, opis). */
USTRUCT(BlueprintType)
struct FDecisionError
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bHasError = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EDecisionErrorClass ErrorClass = EDecisionErrorClass::None;

	/** Waga tekstowa: niska / średnia / wysoka / krytyczna. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Severity;

	/** Waga liczbowa 0..1 (audyt: błędy poważne od 0.75). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float SeverityScore = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Description;
};

/** Korekta błędu decyzji: co NEON zmienił / powinien zmienić. */
USTRUCT(BlueprintType)
struct FDecisionCorrection
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bHasCorrection = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString CorrectionId;

	/** Decyzja, której dotyczy korekta. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString DecisionId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Description;

	/** Konkretne działanie korygujące (np. kalibracja projekcji). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Action;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FDateTime Timestamp;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString TimestampText;
};

/** Wynik ewaluacji decyzji po upływie jej horyzontu. */
USTRUCT(BlueprintType)
struct FDecisionEvaluation
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bEvaluated = false;

	/** Średni błąd bezwzględny skutków tej decyzji. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MeanAbsError = 0.0f;

	/** Werdykt tekstowy (np. zgodne z projekcją / rozbieżność). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Verdict;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Details;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString EvaluatedAtText;
};

/**
 * Pełny wpis księgi odpowiedzialności: decyzja, przesłanki,
 * oczekiwane i rzeczywiste skutki, ewaluacja, błąd, korekta
 * oraz ogniwa łańcucha hashy. Pola tekstowe (TypeText, PremisesText,
 * QBRAINProjectionText, BaselineText) służą UI admina; pola
 * strukturalne służą logice ewaluacji i audytu.
 */
USTRUCT(BlueprintType)
struct FResponsibilityDecision
{
	GENERATED_BODY()

	/** Identyfikator wpisu (rdzeń: DEC-000001; offline: LOCAL-DEC-000001). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Id;

	/** Numer porządkowy wpisu w księdze (kolejność łańcucha). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 Seq = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FDateTime Timestamp;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString TimestampText;

	/** Pokolenie świata w chwili decyzji. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 Generation = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EDecisionType Type = EDecisionType::GameReport;

	/** Typ w formacie rdzenia (snake_case), do filtrowania i UI. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString TypeText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EDecisionSource Source = EDecisionSource::GameReport;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString SourceText;

	/** Wykonawca decyzji (NEON, Marcus, nazwa systemu gry). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Actor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Title;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Description;

	/** Przesłanki SCI decyzji. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FDecisionPremise> Premises;

	/** Projekcja Q-BRAIN 4D użyta jako przesłanka (tekst dla UI). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString QBRAINProjectionText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString QBRAINVariantText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float QBRAINDecisionScore = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float QBRAINMaxRisk = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float QBRAINMinFitness = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString QBRAINReason;

	/** Odniesienia do danych (regiony, gatunki, gracze, zdarzenia). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FString> DataRefs;

	/** Złożony tekst przesłanek dla panelu admina. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString PremisesText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FExpectedEffect> ExpectedEffects;

	/** Stan bazowy metryk w chwili decyzji (metryka -> wartość). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<FString, float> Baseline;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString BaselineText;

	/** Horyzont ewaluacji w pokoleniach (0 = przy najbliższej ewaluacji). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 HorizonGenerations = 1;

	/** Pokolenie, od którego decyzja należy do ewaluacji. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 DueGeneration = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EDecisionStatus Status = EDecisionStatus::Pending;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString StatusText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FActualEffect> ActualEffects;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FDecisionEvaluation Evaluation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FDecisionError Error;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FDecisionCorrection Correction;

	/** Hash poprzedniego wpisu księgi (łańcuch integralności). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString PrevHash;

	/** Hash tego wpisu (liczony z pól rejestracji + PrevHash). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString EntryHash;

	/** Wpis pochodzi z rdzenia NEON-a (false = księga lokalna). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bFromCore = false;

	/** Wpis istnieje tylko lokalnie (rdzeń był niedostępny). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bLocalOnly = false;
};

/**
 * Audyt księgi odpowiedzialności: podsumowanie dla admina Marcusa —
 * liczby decyzji, błędy wg klas, trafność projekcji Q-BRAIN,
 * integralność łańcucha hashy, błędy poważne i decyzje należne.
 */
USTRUCT(BlueprintType)
struct FResponsibilityAudit
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bAvailable = false;

	/** Audyt z rdzenia (false = policzony lokalnie z księgi offline). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bFromCore = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 TotalDecisions = 0;

	/** Liczby decyzji wg typu (klucz: typ rdzenia, snake_case). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<FString, int32> ByType;

	/** Liczby decyzji wg źródła (klucz: źródło rdzenia). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<FString, int32> BySource;

	/** Decyzje po ewaluacji (evaluated + corrected + error_detected). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 EvaluatedCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 PendingCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 ErrorCount = 0;

	/** Błędy wg klasy (klucz: klasa rdzenia, snake_case). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<FString, int32> ErrorsByClass;

	/** Trafność projekcji: średni błąd bezwzględny skutków. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float ProjectionMeanAbsError = 0.0f;

	/** Liczba zmierzonych skutków w statystyce trafności. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 ProjectionSamples = 0;

	/** Czy łańcuch hashy księgi jest nienaruszony. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bChainValid = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 ChainEntries = 0;

	/** Identyfikatory decyzji z błędami poważnymi. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FString> SeriousErrorIds;

	/** Opisy błędów poważnych dla panelu admina. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FString> SeriousErrorsText;

	/** Identyfikatory decyzji oczekujących, już należnych do ewaluacji. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FString> PendingDueIds;

	/** Jednoakapitowe podsumowanie audytu dla HUD admina. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString SummaryText;
};

// --- Konwersje enum <-> format rdzenia (snake_case) i nazwy UI ---

inline FString DecisionTypeToCoreString(EDecisionType Type)
{
	switch (Type)
	{
	case EDecisionType::Evolution: return TEXT("evolution");
	case EDecisionType::WorldEvent: return TEXT("world_event");
	case EDecisionType::FateQuest: return TEXT("fate_quest");
	case EDecisionType::Earthquake: return TEXT("earthquake");
	case EDecisionType::PortalClosure: return TEXT("portal_closure");
	case EDecisionType::AlgorithmCorrection: return TEXT("algorithm_correction");
	case EDecisionType::MetaseedPlan: return TEXT("metaseed_plan");
	case EDecisionType::AdminCommand: return TEXT("admin_command");
	case EDecisionType::GameReport:
	default: return TEXT("game_report");
	}
}

inline FString DecisionSourceToCoreString(EDecisionSource Source)
{
	switch (Source)
	{
	case EDecisionSource::NeonAutonomous: return TEXT("neon_autonomous");
	case EDecisionSource::AdminCommand: return TEXT("admin_command");
	case EDecisionSource::GameReport:
	default: return TEXT("game_report");
	}
}

inline FString DecisionStatusToCoreString(EDecisionStatus Status)
{
	switch (Status)
	{
	case EDecisionStatus::Evaluated: return TEXT("evaluated");
	case EDecisionStatus::ErrorDetected: return TEXT("error_detected");
	case EDecisionStatus::Corrected: return TEXT("corrected");
	case EDecisionStatus::Pending:
	default: return TEXT("pending");
	}
}

inline FString DecisionErrorClassToCoreString(EDecisionErrorClass ErrorClass)
{
	switch (ErrorClass)
	{
	case EDecisionErrorClass::PremiseError: return TEXT("premise_error");
	case EDecisionErrorClass::ProjectionError: return TEXT("projection_error");
	case EDecisionErrorClass::ExecutionError: return TEXT("execution_error");
	case EDecisionErrorClass::RandomEvent: return TEXT("random_event");
	case EDecisionErrorClass::None:
	default: return TEXT("none");
	}
}

/** Normalizacja klucza tekstowego: małe litery, bez _ / spacji / -. */
inline FString NormalizeResponsibilityKey(const FString& Text)
{
	FString Key = Text.ToLower();
	Key.ReplaceInline(TEXT("_"), TEXT(""));
	Key.ReplaceInline(TEXT(" "), TEXT(""));
	Key.ReplaceInline(TEXT("-"), TEXT(""));
	return Key;
}

inline EDecisionType DecisionTypeFromString(const FString& Text)
{
	const FString Key = NormalizeResponsibilityKey(Text);
	if (Key == TEXT("evolution")) return EDecisionType::Evolution;
	if (Key == TEXT("worldevent")) return EDecisionType::WorldEvent;
	if (Key == TEXT("fatequest")) return EDecisionType::FateQuest;
	if (Key == TEXT("earthquake")) return EDecisionType::Earthquake;
	if (Key == TEXT("portalclosure")) return EDecisionType::PortalClosure;
	if (Key == TEXT("algorithmcorrection")) return EDecisionType::AlgorithmCorrection;
	if (Key == TEXT("metaseedplan")) return EDecisionType::MetaseedPlan;
	if (Key == TEXT("admincommand")) return EDecisionType::AdminCommand;
	return EDecisionType::GameReport;
}

inline EDecisionSource DecisionSourceFromString(const FString& Text)
{
	const FString Key = NormalizeResponsibilityKey(Text);
	if (Key == TEXT("neonautonomous") || Key == TEXT("neon")) return EDecisionSource::NeonAutonomous;
	if (Key == TEXT("admincommand") || Key == TEXT("admin")) return EDecisionSource::AdminCommand;
	return EDecisionSource::GameReport;
}

inline EDecisionStatus DecisionStatusFromString(const FString& Text)
{
	const FString Key = NormalizeResponsibilityKey(Text);
	if (Key == TEXT("evaluated")) return EDecisionStatus::Evaluated;
	if (Key == TEXT("errordetected") || Key == TEXT("error")) return EDecisionStatus::ErrorDetected;
	if (Key == TEXT("corrected")) return EDecisionStatus::Corrected;
	return EDecisionStatus::Pending;
}

inline EDecisionErrorClass DecisionErrorClassFromString(const FString& Text)
{
	const FString Key = NormalizeResponsibilityKey(Text);
	if (Key == TEXT("premiseerror") || Key == TEXT("premise")) return EDecisionErrorClass::PremiseError;
	if (Key == TEXT("projectionerror") || Key == TEXT("projection")) return EDecisionErrorClass::ProjectionError;
	if (Key == TEXT("executionerror") || Key == TEXT("execution")) return EDecisionErrorClass::ExecutionError;
	if (Key == TEXT("randomevent") || Key == TEXT("random")) return EDecisionErrorClass::RandomEvent;
	return EDecisionErrorClass::None;
}

/** Polska nazwa typu decyzji do UI admina. */
inline FString DecisionTypeDisplayName(EDecisionType Type)
{
	switch (Type)
	{
	case EDecisionType::Evolution: return TEXT("Ewolucja");
	case EDecisionType::WorldEvent: return TEXT("Wydarzenie świata");
	case EDecisionType::FateQuest: return TEXT("Zadanie losu");
	case EDecisionType::Earthquake: return TEXT("Trzęsienie ziemi");
	case EDecisionType::PortalClosure: return TEXT("Zamknięcie portalu");
	case EDecisionType::AlgorithmCorrection: return TEXT("Korekta algorytmu");
	case EDecisionType::MetaseedPlan: return TEXT("Plan METASeed");
	case EDecisionType::AdminCommand: return TEXT("Komenda admina");
	case EDecisionType::GameReport:
	default: return TEXT("Raport gry");
	}
}

inline FString DecisionSourceDisplayName(EDecisionSource Source)
{
	switch (Source)
	{
	case EDecisionSource::NeonAutonomous: return TEXT("NEON");
	case EDecisionSource::AdminCommand: return TEXT("Admin Marcus");
	case EDecisionSource::GameReport:
	default: return TEXT("Gra");
	}
}

inline FString DecisionStatusDisplayName(EDecisionStatus Status)
{
	switch (Status)
	{
	case EDecisionStatus::Evaluated: return TEXT("ewaluowana");
	case EDecisionStatus::ErrorDetected: return TEXT("błąd wykryty");
	case EDecisionStatus::Corrected: return TEXT("skorygowana");
	case EDecisionStatus::Pending:
	default: return TEXT("oczekuje");
	}
}

inline FString DecisionErrorClassDisplayName(EDecisionErrorClass ErrorClass)
{
	switch (ErrorClass)
	{
	case EDecisionErrorClass::PremiseError: return TEXT("błąd przesłanki");
	case EDecisionErrorClass::ProjectionError: return TEXT("błąd projekcji");
	case EDecisionErrorClass::ExecutionError: return TEXT("błąd wykonania");
	case EDecisionErrorClass::RandomEvent: return TEXT("zdarzenie losowe");
	case EDecisionErrorClass::None:
	default: return TEXT("brak błędu");
	}
}
