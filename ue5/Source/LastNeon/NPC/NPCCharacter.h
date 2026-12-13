#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "LastNeonTypes.h"
#include "NPC/NPCTypes.h"
#include "NPCCharacter.generated.h"

class USurvivalComponent;
class UNPCPsychologyComponent;
class UMarketComponent;
class ANPCCharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnNPCDied, ANPCCharacter*, NPC, AActor*, Killer);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FOnNPCReaction, ANPCCharacter*, NPC, AActor*, Player, ENPCReaction, Reaction, FString, Dialogue);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnNPCGesturePlayed, ANPCCharacter*, NPC, ENPCGesture, Gesture);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnNPCShout, ANPCCharacter*, NPC, FString, PlayerName);

/**
 * NPC Last Neon (etap 7): ocalały, handlarz, strażnik, łowca nagród,
 * medyk albo starszy. Reaguje na to, czy gracz jest niewinny/neutralny
 * (czysty), czy winny — według moralności postrzeganej przez własną
 * psychologię (UNPCPsychologyComponent: osobowość, emocje, pamięć czynów).
 *
 * Zdrowie trzyma USurvivalComponent (jak u neonowego wilka). Handlarz
 * dostaje UMarketComponent (ceny i odmowa handlu wynikają z psychologii).
 * Zachowaniem steruje ANPCAIController (praca, rozmowa, pomoc, ucieczka,
 * alarm, konfrontacja, obrona, polowanie za nagrodę, odmowa handlu).
 *
 * Atak na NPC jest czynem HarmedSurvivor napastnika: NPC zapamiętuje go,
 * a ReputationSubsystem powiadamia świadków i puszcza plotkę. Śmierć NPC
 * rejestruje czyn zabójcy (FateComponent) i zgłasza go świadkom.
 */
UCLASS()
class LASTNEON_API ANPCCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ANPCCharacter();

	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Obrażenia trafiają do SurvivalComponent; zapamiętujemy napastnika i zgłaszamy czyn. */
	virtual float TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC")
	TObjectPtr<USurvivalComponent> SurvivalComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC")
	TObjectPtr<UNPCPsychologyComponent> PsychologyComponent;

	/** Rynek handlarza; tworzony tylko gdy Role == Trader (bHasMarket). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC")
	TObjectPtr<UMarketComponent> MarketComponent;

	/** Unikalny identyfikator NPC (seed osobowości, klucz zapisu i świadka NEON-a). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	FName NPCId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	FString DisplayName = TEXT("Ocalały");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	ENPCRole Role = ENPCRole::Survivor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	ELastNeonRegion HomeRegion = ELastNeonRegion::BielskoBiala;

	/** Dom / punkt pracy NPC (AI wraca tu po ucieczce i pracuje wokół niego). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC")
	FVector HomeLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "NPC")
	bool bHasMarket = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	float MaxHealth = 100.0f;

	/** Obrażenia ataku wręcz w obronie / polowaniu (AI: TryStrike). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	float MeleeDamage = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	float WalkSpeed = 280.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	float SprintSpeed = 540.0f;

	/** Promień krzyku alarmowego (NPC w tym zasięgu zostają zaalarmowani). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	float ShoutRadius = 2500.0f;

	UPROPERTY(BlueprintAssignable, Category = "NPC")
	FOnNPCDied OnNPCDied;

	/** Reakcja na gracza przy interakcji (UI dialogu / Blueprint). */
	UPROPERTY(BlueprintAssignable, Category = "NPC")
	FOnNPCReaction OnNPCReaction;

	/** Gest do odegrania (animacje w Blueprint mesha). */
	UPROPERTY(BlueprintAssignable, Category = "NPC")
	FOnNPCGesturePlayed OnGesturePlayed;

	/** Krzyk alarmowy (woła straż / ostrzega sąsiadów o winnym graczu). */
	UPROPERTY(BlueprintAssignable, Category = "NPC")
	FOnNPCShout OnNPCShout;

	/**
	 * Konfiguracja po spawnie z kodu: tożsamość, rola, region, osobowość,
	 * rynek handlarza i odtworzenie zapisanego stanu psychologii.
	 */
	UFUNCTION(BlueprintCallable, Category = "NPC")
	void InitializeNPC(FName InNPCId, const FString& InDisplayName, ENPCRole InRole, ELastNeonRegion InHomeRegion);

	/**
	 * Rozmowa z graczem: zwraca kwestię dialogową, gra gest reakcji,
	 * broadcastuje OnNPCReaction i oferuje zadanie zaufania/odkupienia
	 * (QuestComponent gracza), gdy psychologia na to pozwala.
	 * Medyk ufający czystemu graczowi leczy go przy rozmowie.
	 */
	UFUNCTION(BlueprintCallable, Category = "NPC")
	FString Interact(AActor* Player);

	/** Gest reakcji (delegat dla Blueprint + log). */
	UFUNCTION(BlueprintCallable, Category = "NPC")
	void PlayGesture(ENPCGesture Gesture);

	UFUNCTION(BlueprintPure, Category = "NPC")
	ENPCGesture GetGestureForReaction(ENPCReaction Reaction) const;

	/** Bieżąca reakcja na gracza (AI / UI). */
	UFUNCTION(BlueprintPure, Category = "NPC")
	ENPCReaction GetReactionForPlayer(AActor* Player) const;

	/** Alarm: NPC wie o winnym graczu (krzyk sąsiada / alarm straży). */
	UFUNCTION(BlueprintCallable, Category = "NPC")
	void RaiseAlarm(const FString& PlayerName, float DurationSeconds = 25.0f);

	/** Krzyk: alarmuje siebie i NPC w promieniu ShoutRadius, broadcastuje OnNPCShout. */
	UFUNCTION(BlueprintCallable, Category = "NPC")
	void ShoutAlarm(const FString& PlayerName);

	UFUNCTION(BlueprintPure, Category = "NPC")
	bool IsAlarmed() const;

	UFUNCTION(BlueprintPure, Category = "NPC")
	bool IsDead() const { return bIsDead; }

	UFUNCTION(BlueprintPure, Category = "NPC")
	float GetHealthPercent() const;

	/** NPC zadał obrażenia celowi (AI): podstawa samoobrony zabójcy. */
	UFUNCTION(BlueprintCallable, Category = "NPC")
	void NotifyDealtDamage(AActor* Target);

	/** Czy NPC atakował tego gracza w ostatnich sekundach (samoobrona). */
	UFUNCTION(BlueprintPure, Category = "NPC")
	bool WasAttacking(AActor* Target, float WithinSeconds = 8.0f) const;

	/** Ostatni napastnik i czas ataku (AI: stan Defend). */
	UFUNCTION(BlueprintPure, Category = "NPC")
	AActor* GetLastAttacker() const { return LastAttacker.Get(); }

	UFUNCTION(BlueprintPure, Category = "NPC")
	float GetLastAttackTime() const { return LastAttackTime; }

	/** Czy NPC był atakowany w ostatnich sekundach (AI: obrona ma pierwszeństwo). */
	UFUNCTION(BlueprintPure, Category = "NPC")
	bool WasRecentlyAttacked(float WithinSeconds = 6.0f) const;

	/** Nazwa gracza, którego dotyczy alarm (AI: kogo się bać / konfrontować). */
	UPROPERTY(BlueprintReadOnly, Category = "NPC")
	FString AlarmPlayerName;

private:
	UFUNCTION()
	void HandleDeath();

	/** Tworzy MarketComponent dla handlarza / usuwa przy zmianie roli. */
	void EnsureMarketComponent();

	/** Zgłoszenie czynu HarmedSurvivor napastnika (throttle: raz na 10 s na NPC). */
	void ReportHarmDeed(AActor* Attacker, bool bLethal);

	/** Klasyfikacja zabójstwa: niewinny / samoobrona / winny / cel kontraktu. */
	ELastNeonDeed ClassifyKillDeed(AActor* Killer) const;

	/** Konsekwencje śmierci: rynek zamknięty, żałoba sąsiadów, zadania dawcy przepadają. */
	void ApplyDeathConsequences(AActor* Killer);

	TWeakObjectPtr<AActor> LastDealtDamageTarget;
	float LastDealtDamageTime = -1000.0f;

	bool bIsDead = false;
	bool bAlarmed = false;
	float AlarmEndTime = 0.0f;
	float LastAttackTime = -1000.0f;
	float LastHarmReportTime = -1000.0f;
	TWeakObjectPtr<AActor> LastAttacker;
};
