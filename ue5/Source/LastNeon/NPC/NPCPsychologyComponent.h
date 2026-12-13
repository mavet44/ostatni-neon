#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LastNeonTypes.h"
#include "NPC/NPCTypes.h"
#include "NPCPsychologyComponent.generated.h"

/**
 * Psychologia NPC: osobowość, emocje i pamięć czynów graczy.
 *
 * NPC ocenia gracza wyłącznie na podstawie tego, co sam widział
 * (czyny witnessed — pełna waga, zanikanie 90 dni) i co usłyszał
 * (plotki — waga obniżona, zanikanie 30 dni). Ocena jest reputacją,
 * nie prawdą: winny bez świadków uchodzi za czystego. Reakcja wynika
 * z macierzy ścieżka losu x osobowość x emocje: czysty dostaje zaufanie,
 * pomoc, schronienie i rabaty; winny — strach, odmowę handlu, chciwe
 * ceny, konfrontację, alarm straży albo polowanie łowcy nagród.
 * Empatyczny NPC daje winnemu szansę odkupienia (zadanie odkupienia).
 *
 * Czas świata w dniach to czas rzeczywisty (czwarty wymiar);
 * Q-BRAIN 4D: t jest zmienną obliczeniową zanikania pamięci —
 * wkład wspomnienia maleje wykładniczo z wiekiem w dniach.
 */
UCLASS(ClassGroup = (LastNeon), meta = (BlueprintSpawnableComponent))
class LASTNEON_API UNPCPsychologyComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNPCPsychologyComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Identyfikator NPC (seed osobowości deterministycznej + klucz zapisu). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC|Psychology")
	FName NPCId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC|Psychology")
	ENPCRole Role = ENPCRole::Survivor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC|Psychology")
	FNPCPersonality Personality;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC|Psychology")
	FNPCEmotions Emotions;

	/** Pamięć czynów graczy (per nazwa konta); starsze wspomnienia zanikają w ocenie. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "NPC|Psychology")
	TArray<FNPCDeedMemory> Memories;

	/**
	 * Inicjalizacja osobowości deterministycznie z NPCId (seed) i presetu roli.
	 * Wywołuje NPCCharacter po ustawieniu NPCId i Role; ponowne wywołanie
	 * z tym samym NPCId daje tę samą osobowość (stabilna między sesjami).
	 */
	UFUNCTION(BlueprintCallable, Category = "NPC|Psychology")
	void InitializePersonality(FName InNPCId, ENPCRole InRole);

	/**
	 * NPC widzi czyn gracza na własne oczy (bPersonal=true) albo słyszy
	 * o nim z bliska (bPersonal=false, np. krzyk świadka). RumorId wiąże
	 * wspomnienie z plotką ReputationSubsystem (dedup: ta sama plotka
	 * nie jest zapamiętywana dwa razy); -1 = bez plotki.
	 */
	UFUNCTION(BlueprintCallable, Category = "NPC|Psychology")
	void ObserveDeed(const FString& PlayerName, ELastNeonDeed Deed, bool bPersonal, float Strength, ELastNeonRegion Region, int64 RumorId = -1);

	/** NPC słyszy plotkę o czynie gracza (słabsza waga, szybsze zanikanie, dedup po RumorId). */
	UFUNCTION(BlueprintCallable, Category = "NPC|Psychology")
	void HearRumor(const FString& PlayerName, ELastNeonDeed Deed, float Strength, ELastNeonRegion Region, const FString& SourceName, int64 RumorId = -1);

	/** Ocena gracza z pamięci tego NPC (reputacja, nie prawda). */
	UFUNCTION(BlueprintPure, Category = "NPC|Psychology")
	FNPCPlayerJudgment EvaluatePlayer(const FString& PlayerName) const;

	/** Reakcja na gracza wg macierzy ścieżka x osobowość x emocje. */
	UFUNCTION(BlueprintPure, Category = "NPC|Psychology")
	ENPCReaction DecideReaction(const FString& PlayerName) const;

	/**
	 * Mnożnik cen dla gracza: czysty 0.8-0.9 (empatia pogłębia rabat),
	 * neutralny 1.0, winny przy chciwym handlu 1.6. Przy odmowie handlu
	 * CanTradeWithPlayer zwraca false i rynek blokuje transakcję.
	 */
	UFUNCTION(BlueprintPure, Category = "NPC|Psychology")
	float GetPriceMultiplierForPlayer(const FString& PlayerName) const;

	UFUNCTION(BlueprintPure, Category = "NPC|Psychology")
	bool CanTradeWithPlayer(const FString& PlayerName) const;

	/** Schronienie dla czystego gracza (Pure i empatia >= 0.5). */
	UFUNCTION(BlueprintPure, Category = "NPC|Psychology")
	bool OffersShelter(const FString& PlayerName) const;

	/** Zadanie zaufania dla czystego gracza (Pure i pewność oceny >= 0.3). */
	UFUNCTION(BlueprintPure, Category = "NPC|Psychology")
	bool OffersTrustQuest(const FString& PlayerName) const;

	/** Szansa odkupienia dla winnego (Guilty i empatia >= 0.4). */
	UFUNCTION(BlueprintPure, Category = "NPC|Psychology")
	bool OffersRedemptionQuest(const FString& PlayerName) const;

	/** Polska kwestia dialogowa dopasowana do ścieżki i reakcji (min. 3 warianty na ścieżkę). */
	UFUNCTION(BlueprintPure, Category = "NPC|Psychology")
	FString GetDialogueLine(const FString& PlayerName, bool bGreeting) const;

	/** Podbicie emocji z zewnątrz (np. atak na NPC: strach i gniew). */
	UFUNCTION(BlueprintCallable, Category = "NPC|Psychology")
	void ApplyEmotionDelta(float FearDelta, float TrustDelta, float AngerDelta, float GratitudeDelta);

	UFUNCTION(BlueprintCallable, Category = "NPC|Psychology")
	FNPCSaveState GetSaveState() const;

	UFUNCTION(BlueprintCallable, Category = "NPC|Psychology")
	void RestoreSaveState(const FNPCSaveState& State);

	/** Czas świata w dniach: czas rzeczywisty (czwarty wymiar) / 86400. */
	static double GetWorldTimeDays();

	/** Czy NPC pamięta już plotkę o podanym ID (dedup propagacji). */
	UFUNCTION(BlueprintPure, Category = "NPC|Psychology")
	bool HasRumor(int64 RumorId) const;

private:
	/** Poziom bazowy emocji wynikający z osobowości (cel zanikania w Tick). */
	FNPCEmotions GetEmotionBaseline() const;

	/** Wkład emocjonalny czynu: krzywda -> strach/gniew, pomoc -> zaufanie/wdzięczność. */
	void ApplyDeedEmotions(float Weight, bool bPersonal, float Strength);

	/** Dodaje wspomnienie z limitem pamięci (najsłabsze/najstarsze wypadają). */
	void AddMemory(const FNPCDeedMemory& Memory);

	/** Deterministyczny wybór wariantu dialogu z NPCId i dnia świata. */
	int32 PickDialogueVariant(int32 VariantCount, bool bGreeting) const;

	bool bPersonalityInitialized = false;
};
