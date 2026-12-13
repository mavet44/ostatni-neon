#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LastNeonTypes.h"
#include "FateComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnFateChanged, EFatePath, NewPath, float, MoralityScore);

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
