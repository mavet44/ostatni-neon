#pragma once

#include "CoreMinimal.h"
#include "LastNeonTypes.h"
#include "NPCTypes.generated.h"

/**
 * Typy systemu NPC Last Neon (etap 7): reakcje na moralność gracza.
 *
 * Wymóg świata: NPC reagują na to, czy ktoś jest niewinny/neutralny
 * (czysty), czy winny — według moralności i psychologii. Każdy NPC ma
 * osobowość (cechy 0..1), emocje (strach, zaufanie, gniew, wdzięczność)
 * i pamięć czynów graczy: czyny widziane na własne oczy ważą najmocniej,
 * plotki słabiej i zanikają szybciej. Ocena gracza przez NPC (reputacja)
 * NIE jest prawdą o graczu: winny bez świadków uchodzi za czystego,
 * a czysty oskarżony plotką może być traktowany jak winny.
 * Prawdę zna FateComponent gracza i rdzeń NEON-a; NPC znają tylko
 * to, co widzieli i usłyszeli (Q-BRAIN 4D: czas jako zmienna obliczeniowa
 * zanikania pamięci i propagacji plotek).
 */

/** Rola NPC w świecie Meta Universum. */
UENUM(BlueprintType)
enum class ENPCRole : uint8
{
	Survivor		UMETA(DisplayName = "Ocalały"),
	Trader			UMETA(DisplayName = "Handlarz"),
	Guard			UMETA(DisplayName = "Strażnik"),
	BountyHunter	UMETA(DisplayName = "Łowca nagród"),
	Healer			UMETA(DisplayName = "Medyk"),
	Elder			UMETA(DisplayName = "Starszy"),
	GuildContact	UMETA(DisplayName = "Kontakt gildii zabójców")
};

/** Stan zachowania NPC (AI: NPCAIController). */
UENUM(BlueprintType)
enum class ENPCState : uint8
{
	Work			UMETA(DisplayName = "Praca"),
	Talk			UMETA(DisplayName = "Rozmowa"),
	Help			UMETA(DisplayName = "Pomoc"),
	Flee			UMETA(DisplayName = "Ucieczka"),
	Alert			UMETA(DisplayName = "Alarm"),
	Confront		UMETA(DisplayName = "Konfrontacja"),
	Defend			UMETA(DisplayName = "Obrona"),
	Hunt			UMETA(DisplayName = "Polowanie"),
	RefuseTrade		UMETA(DisplayName = "Odmowa handlu")
};

/**
 * Reakcja NPC na gracza wynikająca z oceny jego czynów i psychologii NPC.
 * Czysty (Pure): Welcome / TrustHelp. Neutralny: PoliteCaution (handlarz:
 * Welcome bez rabatu). Winny (Guilty): FearAvoid, RefuseTrade, GreedyTrade,
 * Confront, AlertGuards albo HuntBounty — zależnie od odwagi, sprawiedliwości,
 * lojalności, chciwości i strachliwości NPC.
 */
UENUM(BlueprintType)
enum class ENPCReaction : uint8
{
	Welcome			UMETA(DisplayName = "Powitanie"),
	TrustHelp		UMETA(DisplayName = "Zaufanie i pomoc"),
	PoliteCaution	UMETA(DisplayName = "Uprzejma ostrożność"),
	FearAvoid		UMETA(DisplayName = "Strach i unikanie"),
	RefuseTrade		UMETA(DisplayName = "Odmowa handlu"),
	GreedyTrade		UMETA(DisplayName = "Chciwy handel"),
	Confront		UMETA(DisplayName = "Konfrontacja"),
	AlertGuards		UMETA(DisplayName = "Alarm straży"),
	HuntBounty		UMETA(DisplayName = "Polowanie za nagrodę")
};

/** Gest NPC (animacje podpina Blueprint przez delegat OnGesturePlayed). */
UENUM(BlueprintType)
enum class ENPCGesture : uint8
{
	Bow				UMETA(DisplayName = "Ukłon"),
	Wave			UMETA(DisplayName = "Machanie"),
	StepBack		UMETA(DisplayName = "Krok w tył"),
	PointAt			UMETA(DisplayName = "Wskazanie palcem"),
	RaiseHands		UMETA(DisplayName = "Uniesione ręce"),
	KneelHelp		UMETA(DisplayName = "Klęknięcie z pomocą")
};

/**
 * Osobowość NPC: stałe cechy 0..1 generowane deterministycznie z NPCId
 * i presetów ról (NPCPsychologyComponent). Cechy decydują o reakcji
 * na winnego gracza: odważny i sprawiedliwy konfrontuje, lojalny woła
 * straż, chciwy handlarz podnosi ceny, strachliwy ucieka.
 */
USTRUCT(BlueprintType)
struct FNPCPersonality
{
	GENERATED_BODY()

	/** Odwaga: konfrontacja i obrona zamiast ucieczki. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	float Courage = 0.5f;

	/** Empatia: pomoc czystemu, szansa odkupienia dla winnego, rabaty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	float Empathy = 0.5f;

	/** Chciwość: handlarz z winnego zdziera wyższe ceny zamiast odmawiać. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	float Greed = 0.5f;

	/** Lojalność wobec wspólnoty: alarmowanie straży o winnym. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	float Loyalty = 0.5f;

	/** Strachliwość: ucieczka przed winnym, wyższy bazowy strach. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	float Fearfulness = 0.5f;

	/** Sprawiedliwość: gniew na krzywdzicieli, konfrontacja winnych. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	float Justice = 0.5f;
};

/**
 * Emocje NPC 0..1: zmienne w czasie, zanikają ku poziomowi bazowemu
 * wynikającemu z osobowości. Czyny widziane na własne oczy podbijają
 * emocje mocniej niż plotki.
 */
USTRUCT(BlueprintType)
struct FNPCEmotions
{
	GENERATED_BODY()

	/** Strach: rośnie po widzianej krzywdzie; wysoki strach = unikanie gracza. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	float Fear = 0.0f;

	/** Zaufanie: rośnie po widzianej pomocy; otwiera pomoc i zadania zaufania. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	float Trust = 0.0f;

	/** Gniew: rośnie po krzywdzie (mocniej u sprawiedliwych); napędza konfrontację. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	float Anger = 0.0f;

	/** Wdzięczność: rośnie po pomocy i uratowaniu życia; pogłębia rabaty i schronienie. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	float Gratitude = 0.0f;
};

/**
 * Jedno wspomnienie NPC o czynie gracza.
 * bWitnessedPersonally = NPC widział czyn na własne oczy (pełna waga,
 * wolne zanikanie 90 dni); inaczej plotka (waga obniżona, zanikanie
 * 30 dni, źródło w SourceName). WorldTimeDays to czas świata w dniach
 * (czas rzeczywisty = czwarty wymiar; Q-BRAIN 4D: t jest zmienną
 * obliczeniową zanikania pamięci). RumorId (-1 = brak plotki) pozwala
 * odrzucić tę samą plotkę słyszaną drugi raz.
 */
USTRUCT(BlueprintType)
struct FNPCDeedMemory
{
	GENERATED_BODY()

	/** Nazwa konta gracza, którego dotyczy czyn (identyfikacja: PlayerAccountSubsystem / PlayerState). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	FString PlayerName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	ELastNeonDeed Deed = ELastNeonDeed::HelpedSurvivor;

	/** Waga czynu z FateComponent::GetDeedWeight (ujemna = krzywda, dodatnia = pomoc). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	float Weight = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	bool bWitnessedPersonally = false;

	/** Źródło plotki (nazwa NPC/regionu); puste przy czynie widzianym osobiście. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	FString SourceName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	ELastNeonRegion Region = ELastNeonRegion::BielskoBiala;

	/** Czas świata zapamiętania czynu w dniach (FDateTime::Now / 86400). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	double WorldTimeDays = 0.0;

	/** Siła wspomnienia 0..1 (plotki słabną z każdym hopem propagacji). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	float Strength = 1.0f;

	/** ID plotki z ReputationSubsystem; -1 = wspomnienie bez plotki (dedup plotek). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	int64 RumorId = -1;
};

/**
 * Ocena gracza przez NPC (reputacja w oczach tego NPC, nie prawda):
 * postrzegana moralność -100..100, ścieżka losu wg progów FateComponent
 * (Pure >= 30, Guilty <= -30) i pewność oceny rosnąca z liczbą czynów
 * widzianych osobiście.
 */
USTRUCT(BlueprintType)
struct FNPCPlayerJudgment
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	float PerceivedMorality = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	EFatePath PerceivedPath = EFatePath::Neutral;

	/** Pewność oceny 0..1 (czyny widziane osobiście liczą się najmocniej). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	float Confidence = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	int32 KnownDeedCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	int32 WitnessedDeedCount = 0;
};

/** Stan NPC do zapisu gry (osobowość, emocje, pamięć czynów). */
USTRUCT(BlueprintType)
struct FNPCSaveState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	FName NPCId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	FNPCPersonality Personality;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	FNPCEmotions Emotions;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	TArray<FNPCDeedMemory> Memories;
};

/**
 * Plotka o czynie gracza propagowana przez ReputationSubsystem w czasie.
 * Skala czasu plotki (beta): 1 hop = 120 s czasu sesji (odpowiednik
 * „godzin" świata; docelowo godziny świata NEON-a). Zanikanie siły
 * wspomnień liczy się osobno w dniach rzeczywistych (WorldTimeDays).
 * Zniekształcenie: złe wieści rosną (x1.15), dobre maleją (x0.9),
 * a każdy kolejny region słyszy słabszą wersję (x0.55), maks. 3 hopy.
 */
USTRUCT(BlueprintType)
struct FRumor
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Reputation")
	int64 RumorId = -1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Reputation")
	FString PlayerName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Reputation")
	ELastNeonDeed Deed = ELastNeonDeed::HelpedSurvivor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Reputation")
	ELastNeonRegion OriginRegion = ELastNeonRegion::BielskoBiala;

	/** Czas świata powstania plotki w dniach (zanikanie pamięci). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Reputation")
	double CreatedDays = 0.0;

	/** Bieżąca siła plotki 0..1 (maleje z hopami, zniekształcana znakiem czynu). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Reputation")
	float Strength = 1.0f;

	/** Czas sesji powstania plotki (propagacja liczona w sekundach sesji). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Reputation")
	float CreatedSessionTime = 0.0f;

	/** Numer dostarczonego hopa: -1 = jeszcze nigdzie, 0 = region pochodzenia, 1..2 = sąsiedzi. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Reputation")
	int32 CurrentHop = -1;

	/** Regiony, do których plotka już dotarła (zbiór odwiedzonych). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Reputation")
	TArray<ELastNeonRegion> DeliveredRegions;

	/** Regiony ostatniego hopa (front BFS: ich sąsiedzi usłyszą plotkę w następnym hopie). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Reputation")
	TArray<ELastNeonRegion> FrontierRegions;
};

/** Prawda o graczu zestawiona z reputacją regionu (mechanika: winny bez świadków uchodzi za czystego). */
USTRUCT(BlueprintType)
struct FTruthVsReputation
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Reputation")
	FString PlayerName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Reputation")
	ELastNeonRegion Region = ELastNeonRegion::BielskoBiala;

	/** Prawdziwa moralność z FateComponent gracza (albo z rdzenia NEON-a). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Reputation")
	float TrueMorality = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Reputation")
	EFatePath TruePath = EFatePath::Neutral;

	/** Moralność postrzegana przez NPC regionu (agregat ocen / rdzeń NEON-a). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Reputation")
	float PerceivedMorality = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Reputation")
	EFatePath PerceivedPath = EFatePath::Neutral;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Reputation")
	float Confidence = 0.0f;

	/** Czy w regionie obowiązuje nagroda za gracza (postrzegana moralność <= -60). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Reputation")
	bool bBountyActive = false;
};

/** Polska nazwa roli NPC do UI i dialogów. */
inline FString GetNPCRoleDisplayName(ENPCRole Role)
{
	switch (Role)
	{
	case ENPCRole::Survivor:		return TEXT("Ocalały");
	case ENPCRole::Trader:			return TEXT("Handlarz");
	case ENPCRole::Guard:			return TEXT("Strażnik");
	case ENPCRole::BountyHunter:	return TEXT("Łowca nagród");
	case ENPCRole::GuildContact:	return TEXT("Kontakt gildii zabójców");
	case ENPCRole::Healer:			return TEXT("Medyk");
	case ENPCRole::Elder:			return TEXT("Starszy");
	default:						return TEXT("Ocalały");
	}
}

/** Polska nazwa reakcji NPC do UI i logów. */
inline FString GetNPCReactionDisplayName(ENPCReaction Reaction)
{
	switch (Reaction)
	{
	case ENPCReaction::Welcome:			return TEXT("Powitanie");
	case ENPCReaction::TrustHelp:		return TEXT("Zaufanie i pomoc");
	case ENPCReaction::PoliteCaution:	return TEXT("Uprzejma ostrożność");
	case ENPCReaction::FearAvoid:		return TEXT("Strach i unikanie");
	case ENPCReaction::RefuseTrade:		return TEXT("Odmowa handlu");
	case ENPCReaction::GreedyTrade:		return TEXT("Chciwy handel");
	case ENPCReaction::Confront:		return TEXT("Konfrontacja");
	case ENPCReaction::AlertGuards:		return TEXT("Alarm straży");
	case ENPCReaction::HuntBounty:		return TEXT("Polowanie za nagrodę");
	default:							return TEXT("Powitanie");
	}
}

/** Ścieżka losu z moralności (progi zgodne z FateComponent::GetFatePath). */
inline EFatePath GetFatePathFromMorality(float Morality)
{
	if (Morality >= 30.0f)
	{
		return EFatePath::Pure;
	}
	if (Morality <= -30.0f)
	{
		return EFatePath::Guilty;
	}
	return EFatePath::Neutral;
}
