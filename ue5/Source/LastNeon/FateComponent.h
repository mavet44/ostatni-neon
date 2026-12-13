#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LastNeonTypes.h"
#include "FateComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnFateChanged, EFatePath, NewPath, float, MoralityScore);

/**
 * Kontekst czynu zabójstwa/pojmania: NEON jako karma rozlicza go
 * w rdzeniu (weryfikacja kontraktów, powrót karmy w czasie), a plotka
 * widzi go tylko przy świadkach. Ciche zabójstwo bez świadków nie
 * zmienia reputacji NPC, ale karma zna prawdę.
 */
USTRUCT(BlueprintType)
struct FKillDeedContext
{
	GENERATED_BODY()

	/** Cel: NPC (npc_trader_krakow), gracz (player:Nazwa) albo stworzenie. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString TargetId;

	/** "npc", "player" albo "creature". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString TargetKind = TEXT("npc");

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bSelfDefense = false;

	/** Ciche zabójstwo: skradanie i brak świadków (brak plotki). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bSilent = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bCapturedAlive = false;

	/** Metoda: "weapon", "poison", "capture", "creature". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Method = TEXT("weapon");

	/** Liczba świadków w promieniu 30 m (plotka rusza tylko przy > 0). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 Witnesses = 0;
};

/**
 * System losu: czyny gracza zmieniają moralność; świat reaguje inaczej
 * na gracza niewinnego i czystego niż na winnego i nieczystego.
 * NEON czyta ten komponent przy dostrajaniu fabuły.
 * Multiplayer: MoralityScore replikuje się do klientów (UI losu, PlayerState),
 * ale czyny rejestruje wyłącznie serwer — klient nie może sam zmienić losu.
 * DeedHistory zostaje tylko na serwerze (zapis), bez replikacji.
 */
UCLASS(ClassGroup = (LastNeon), meta = (BlueprintSpawnableComponent))
class LASTNEON_API UFateComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFateComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** -100 (winny i nieczysty) .. +100 (niewinny i czysty). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, ReplicatedUsing = OnRep_MoralityScore, Category = "Fate")
	float MoralityScore = 0.0f;

	/** Historia czynów: tylko serwer + zapis postępu, celowo bez replikacji. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Fate")
	TArray<ELastNeonDeed> DeedHistory;

	UPROPERTY(BlueprintAssignable, Category = "Fate")
	FOnFateChanged OnFateChanged;

	/** Rejestracja czynu: tylko autorytet (serwer waliduje czyny graczy). */
	UFUNCTION(BlueprintCallable, Category = "Fate")
	void RegisterDeed(ELastNeonDeed Deed);

	/**
	 * Rejestracja czynu zabójstwa/pojmania z kontekstem: los, karma
	 * NEON-a (rdzeń), kontrakty i plotka (tylko przy świadkach).
	 * Wolność zabijania: świat nie blokuje zabójstw, rozlicza je.
	 */
	UFUNCTION(BlueprintCallable, Category = "Fate")
	void RegisterKillDeed(ELastNeonDeed Deed, const FString& TargetId, const FString& TargetKind,
		bool bSelfDefense, bool bSilent, bool bCapturedAlive, const FString& Method);

	UFUNCTION(BlueprintPure, Category = "Fate")
	EFatePath GetFatePath() const;

	/** Mnożnik cen rynkowych: czysty płaci mniej, winny więcej. */
	UFUNCTION(BlueprintPure, Category = "Fate")
	float GetMarketPriceMultiplier() const;

	/** Mnożnik agresji stworzeń: winnego świat atakuje chętniej. */
	UFUNCTION(BlueprintPure, Category = "Fate")
	float GetCreatureAggressionMultiplier() const;

	/** Czy NEON powinien zaoferować zadanie odkupienia. */
	UFUNCTION(BlueprintPure, Category = "Fate")
	bool ShouldOfferRedemptionQuest() const;

	static float GetDeedWeight(ELastNeonDeed Deed);

protected:
	/** Klient: moralność przyszła z serwera — odśwież UI losu. */
	UFUNCTION()
	void OnRep_MoralityScore();
};
