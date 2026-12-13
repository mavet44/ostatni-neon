#pragma once

#include "CoreMinimal.h"
#include "LastNeonTypes.h"
#include "QuestTypes.generated.h"

/**
 * Typy systemu zadań Last Neon.
 * Zadania wspólne są identyczne dla wszystkich graczy, zadania losu NEON
 * dopasowuje do czynów gracza, a fabularne prowadzą główną opowieść.
 */

/** Rodzaj zadania: wspólne, losu albo fabularne. */
UENUM(BlueprintType)
enum class EQuestKind : uint8
{
	Shared	UMETA(DisplayName = "Wspólne"),
	Fate	UMETA(DisplayName = "Losu"),
	Story	UMETA(DisplayName = "Fabularne")
};

/** Rodzaj celu zadania. */
UENUM(BlueprintType)
enum class EQuestObjectiveType : uint8
{
	CollectResource		UMETA(DisplayName = "Zbierz zasób"),
	DestroyObject		UMETA(DisplayName = "Zniszcz obiekt"),
	RescueSurvivor		UMETA(DisplayName = "Uratuj ocalałego"),
	VisitLocation		UMETA(DisplayName = "Odwiedź miejsce"),
	KillCreature		UMETA(DisplayName = "Pokonaj stworzenie"),
	BuildStructure		UMETA(DisplayName = "Zbuduj budowlę"),
	CraftArtifact		UMETA(DisplayName = "Wytwórz artefakt")
};

/** Pojedynczy cel zadania z licznikiem postępu. */
USTRUCT(BlueprintType)
struct FQuestObjective
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quest")
	EQuestObjectiveType Type = EQuestObjectiveType::CollectResource;

	/** Zasób dla celów CollectResource. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quest")
	ELastNeonResource TargetResource = ELastNeonResource::Wood;

	/**
	 * Nazwa celu dla pozostałych typów: obiekt, miejsce, gatunek,
	 * element budowli albo artefakt (np. "Campfire", "NeonHouse").
	 * Puste (NAME_None) = dowolny cel danego typu.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quest")
	FName TargetName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quest")
	int32 RequiredCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quest")
	int32 CurrentCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quest")
	bool bCompleted = false;
};

/** Definicja zadania (katalog budowany w QuestComponent). */
USTRUCT(BlueprintType)
struct FQuestDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quest")
	FName QuestId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quest")
	FString Title;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quest")
	FString Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quest")
	EQuestKind Kind = EQuestKind::Shared;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quest")
	TArray<FQuestObjective> Objectives;

	/** Nagroda XP (za destrukcję XP nie ma — tu nagroda jest za zadanie). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quest")
	int64 RewardXP = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quest")
	TMap<ELastNeonResource, int32> RewardResources;

	/** NPC-dawca zadania (śmierć dawcy = zadanie przepada/zmienia się). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quest")
	FName GiverNPCId = NAME_None;

	/** Czyn rejestrowany u NEON-a po ukończeniu zadania. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quest")
	ELastNeonDeed DeedOnComplete = ELastNeonDeed::CompletedQuest;

	/** Zadanie powtarzalne można przyjąć ponownie po ukończeniu. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quest")
	bool bRepeatable = false;
};

/** Postęp gracza w zadaniu (zapisywany w SaveGame). */
USTRUCT(BlueprintType)
struct FQuestProgress
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quest")
	FName QuestId = NAME_None;

	/** Kopie celów definicji z bieżącym CurrentCount gracza. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quest")
	TArray<FQuestObjective> Objectives;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quest")
	bool bCompleted = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quest")
	bool bFailed = false;
};

/** Polska nazwa zasobu do tekstów celów i UI. */
inline FString GetLastNeonResourceDisplayName(ELastNeonResource Resource)
{
	switch (Resource)
	{
	case ELastNeonResource::Wood:		return TEXT("Drewno");
	case ELastNeonResource::Stone:		return TEXT("Kamień");
	case ELastNeonResource::Scrap:		return TEXT("Złom");
	case ELastNeonResource::NeonShard:	return TEXT("Odłamek neonu");
	case ELastNeonResource::RuneDust:	return TEXT("Pył runiczny");
	case ELastNeonResource::Food:		return TEXT("Żywność");
	case ELastNeonResource::Medicine:	return TEXT("Lekarstwo");
	case ELastNeonResource::Coins:		return TEXT("Monety");
	default:							return TEXT("Zasób");
	}
}

/** Czytelny opis celu z postępem, np. "Zbierz: Drewno (2/5)". */
inline FString GetQuestObjectiveDisplayText(const FQuestObjective& Objective)
{
	FString Verb;
	FString Target;
	switch (Objective.Type)
	{
	case EQuestObjectiveType::CollectResource:
		Verb = TEXT("Zbierz");
		Target = GetLastNeonResourceDisplayName(Objective.TargetResource);
		break;
	case EQuestObjectiveType::DestroyObject:
		Verb = TEXT("Zniszcz");
		Target = Objective.TargetName.IsNone() ? TEXT("obiekt") : Objective.TargetName.ToString();
		break;
	case EQuestObjectiveType::RescueSurvivor:
		Verb = TEXT("Uratuj");
		Target = TEXT("ocalałych");
		break;
	case EQuestObjectiveType::VisitLocation:
		Verb = TEXT("Odwiedź");
		Target = Objective.TargetName.IsNone() ? TEXT("miejsce") : Objective.TargetName.ToString();
		break;
	case EQuestObjectiveType::KillCreature:
		Verb = TEXT("Pokonaj");
		Target = Objective.TargetName.IsNone() ? TEXT("stworzenia") : Objective.TargetName.ToString();
		break;
	case EQuestObjectiveType::BuildStructure:
		Verb = TEXT("Zbuduj");
		Target = Objective.TargetName.IsNone() ? TEXT("budowlę") : Objective.TargetName.ToString();
		break;
	case EQuestObjectiveType::CraftArtifact:
		Verb = TEXT("Wytwórz");
		Target = Objective.TargetName.IsNone() ? TEXT("artefakt") : Objective.TargetName.ToString();
		break;
	default:
		Verb = TEXT("Cel");
		Target = TEXT("");
		break;
	}

	if (Objective.RequiredCount > 1)
	{
		return FString::Printf(TEXT("%s: %s (%d/%d)"), *Verb, *Target, Objective.CurrentCount, Objective.RequiredCount);
	}
	return FString::Printf(TEXT("%s: %s"), *Verb, *Target);
}

/**
 * Konwersja do stanu trackera HUD (kompatybilność z QuestTrackerWidget).
 * Objective zawiera opis pierwszego nieukończonego celu; po ukończeniu
 * wszystkich celów pokazuje opis zadania.
 */
inline FLastNeonQuestState ToTrackerState(const FQuestDefinition& Definition, const FQuestProgress& Progress)
{
	FLastNeonQuestState State;
	State.QuestId = Definition.QuestId;
	State.Title = Definition.Title;
	State.bSharedForAllPlayers = Definition.Kind == EQuestKind::Shared;
	State.bCompleted = Progress.bCompleted || Progress.bFailed;

	State.Objective = Definition.Description;
	for (const FQuestObjective& Objective : Progress.Objectives)
	{
		if (!Objective.bCompleted)
		{
			State.Objective = GetQuestObjectiveDisplayText(Objective);
			break;
		}
	}
	return State;
}
