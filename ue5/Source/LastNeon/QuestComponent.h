#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LastNeonTypes.h"
#include "QuestTypes.h"
#include "QuestComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnQuestUpdated, FName, QuestId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnQuestCompleted, FName, QuestId);

/**
 * System zadań gracza: katalog definicji, postęp celów, nagrody.
 * W BeginPlay przyjmuje zadania wspólne i zadanie losu od NEON-a
 * (NeonWorldSubsystem), więc każdy gracz ma ten sam fundament,
 * a dalsza fabuła zależy od jego czynów.
 */
UCLASS(ClassGroup = (LastNeon), meta = (BlueprintSpawnableComponent))
class LASTNEON_API UQuestComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQuestComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(BlueprintAssignable, Category = "Quest")
	FOnQuestUpdated OnQuestUpdated;

	UPROPERTY(BlueprintAssignable, Category = "Quest")
	FOnQuestCompleted OnQuestCompleted;

	/** Przyjmuje zadanie z katalogu (false: brak definicji, już aktywne albo ukończone niepowtarzalne). */
	UFUNCTION(BlueprintCallable, Category = "Quest")
	bool AcceptQuest(FName QuestId);

	/** Oznacza aktywne zadanie jako nieudane (czyn FailedQuest u NEON-a). */
	UFUNCTION(BlueprintCallable, Category = "Quest")
	void FailQuest(FName QuestId);

	/**
	 * Śmierć NPC-dawcy: jego aktywne zadania przepadają (NEON dostraja
	 * fabułę zadaniem zastępczym przez OnPlayerKillDeed). Zwraca liczbę
	 * przepadłych zadań.
	 */
	UFUNCTION(BlueprintCallable, Category = "Quest")
	int32 FailQuestsFromNPC(FName NPCId);

	UFUNCTION(BlueprintPure, Category = "Quest")
	TArray<FQuestProgress> GetActiveQuests() const { return ActiveQuests; }

	/** Stany dla HUD (QuestTrackerWidget::SetQuests). */
	UFUNCTION(BlueprintPure, Category = "Quest")
	TArray<FLastNeonQuestState> GetTrackerStates() const;

	UFUNCTION(BlueprintPure, Category = "Quest")
	bool IsQuestActive(FName QuestId) const;

	UFUNCTION(BlueprintPure, Category = "Quest")
	bool IsQuestCompleted(FName QuestId) const;

	/** Definicja z katalogu; zwraca false, gdy zadanie nie istnieje. */
	UFUNCTION(BlueprintPure, Category = "Quest")
	bool GetQuestDefinition(FName QuestId, FQuestDefinition& OutDefinition) const;

	UFUNCTION(BlueprintPure, Category = "Quest")
	TArray<FQuestDefinition> GetAllDefinitions() const;

	// --- Hooki postępu: wywołują je inne systemy gry ---

	UFUNCTION(BlueprintCallable, Category = "Quest")
	void NotifyResourceCollected(ELastNeonResource Resource, int32 Amount);

	UFUNCTION(BlueprintCallable, Category = "Quest")
	void NotifyObjectDestroyed(FName TargetName);

	UFUNCTION(BlueprintCallable, Category = "Quest")
	void NotifyCreatureKilled(FName SpeciesName);

	UFUNCTION(BlueprintCallable, Category = "Quest")
	void NotifyLocationVisited(FName LocationName);

	UFUNCTION(BlueprintCallable, Category = "Quest")
	void NotifySurvivorRescued();

	UFUNCTION(BlueprintCallable, Category = "Quest")
	void NotifyStructureBuilt(FName PieceName);

	UFUNCTION(BlueprintCallable, Category = "Quest")
	void NotifyArtifactCrafted(FName ArtifactName);

	// --- Zapis postępu ---

	/** Aktywne i ukończone zadania do zapisu w SaveGame. */
	UFUNCTION(BlueprintCallable, Category = "Quest")
	TArray<FQuestProgress> GetSaveProgress() const;

	/** Odtwarza postęp po wczytaniu zapisu (bez ponownego przyznawania nagród). */
	UFUNCTION(BlueprintCallable, Category = "Quest")
	void RestoreProgress(const TArray<FQuestProgress>& SavedProgress);

private:
	/** Buduje katalog definicji zadań (wspólne, losu, fabularne). */
	void BuildCatalog();

	/** Tworzy definicję zadania losu z stanu NEON-a, gdy brak jej w katalogu. */
	FQuestDefinition BuildDynamicFateDefinition(const FLastNeonQuestState& State) const;

	/** Zwiększa licznik pasujących celów; sprawdza ukończenie zadań. */
	void AdvanceObjectives(EQuestObjectiveType Type, ELastNeonResource Resource, FName TargetName, int32 Amount);

	/** Przyznaje nagrody i zamyka zadanie. */
	void CompleteQuest(FName QuestId);

	/** Cel specjalny "Przetrwaj noc": przejście noc -> świt przy żywym graczu. */
	void CheckSurviveNightObjective();

	FQuestProgress* FindActiveQuest(FName QuestId);
	const FQuestProgress* FindActiveQuest(FName QuestId) const;

	UPROPERTY(SaveGame, Category = "Quest")
	TMap<FName, FQuestDefinition> Definitions;

	UPROPERTY(SaveGame, Category = "Quest")
	TArray<FQuestProgress> ActiveQuests;

	UPROPERTY(SaveGame, Category = "Quest")
	TArray<FName> CompletedQuestIds;

	/** Poprzedni stan nocy do wykrycia świtu w Tick. */
	bool bWasNight = false;
};
