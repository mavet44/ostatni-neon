#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LastNeonTypes.h"
#include "MarketComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FiveParams(FOnTradeCompleted, AActor*, Player, ELastNeonResource, Resource, int32, Amount, int32, TotalPrice, bool, bWasBuy);

/**
 * Rynek NPC: ceny zależne od regionu świata i losu gracza.
 * Groźny region podnosi ceny żywności i lekarstw, wysoki poziom
 * neonu obniża ceny odłamków. Czysty gracz płaci mniej niż winny:
 * rynek NPC bierze ceny z psychologii właściciela (etap 7 —
 * NPCPsychologyComponent: rabat dla czystego, chciwe ceny albo odmowa
 * handlu dla winnego), a rynek bez psychologii wraca do prawdziwej
 * moralności gracza (FateComponent::GetMarketPriceMultiplier).
 * Zapasy odnawiają się każdego dnia świata.
 */
UCLASS(ClassGroup = (LastNeon), meta = (BlueprintSpawnableComponent))
class LASTNEON_API UMarketComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UMarketComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Region rynku (wpływa na ceny przez NeonWorldSubsystem). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Market")
	ELastNeonRegion MarketRegion = ELastNeonRegion::BielskoBiala;

	UPROPERTY(BlueprintAssignable, Category = "Market")
	FOnTradeCompleted OnTradeCompleted;

	/** Cena zakupu jednej sztuki dla danego gracza (monety). */
	UFUNCTION(BlueprintPure, Category = "Market")
	int32 GetBuyPrice(ELastNeonResource Resource, AActor* Player) const;

	/** Cena sprzedaży gracza na rynku: 60% ceny zakupu. */
	UFUNCTION(BlueprintPure, Category = "Market")
	int32 GetSellPrice(ELastNeonResource Resource, AActor* Player) const;

	UFUNCTION(BlueprintPure, Category = "Market")
	int32 GetStock(ELastNeonResource Resource) const;

	/** Gracz kupuje zasób za monety (Coins). */
	UFUNCTION(BlueprintCallable, Category = "Market")
	bool Buy(AActor* Player, ELastNeonResource Resource, int32 Amount);

	/** Gracz sprzedaje zasób za monety. */
	UFUNCTION(BlueprintCallable, Category = "Market")
	bool Sell(AActor* Player, ELastNeonResource Resource, int32 Amount);

	/** Odnawia zapasy do poziomów startowych (nowy dzień świata). */
	UFUNCTION(BlueprintCallable, Category = "Market")
	void Restock();

private:
	void InitializeMarket();

	/** Mnożnik regionalny ceny zasobu (Danger / NeonLevel / MagicLevel / Vegetation). */
	float GetRegionPriceMultiplier(ELastNeonResource Resource) const;

	/** Mnożnik losu gracza (czysty płaci mniej, winny więcej). */
	float GetFatePriceMultiplier(AActor* Player) const;

	UPROPERTY(SaveGame, Category = "Market")
	TMap<ELastNeonResource, int32> BasePrices;

	UPROPERTY(SaveGame, Category = "Market")
	TMap<ELastNeonResource, int32> Stock;

	UPROPERTY(SaveGame, Category = "Market")
	TMap<ELastNeonResource, int32> RestockAmounts;

	UPROPERTY(SaveGame, Category = "Market")
	FDateTime LastRestockDate;
};
