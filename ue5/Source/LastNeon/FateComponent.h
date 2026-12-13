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
 */
UCLASS(ClassGroup = (LastNeon), meta = (BlueprintSpawnableComponent))
class LASTNEON_API UFateComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFateComponent();

	/** -100 (winny i nieczysty) .. +100 (niewinny i czysty). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Fate")
	float MoralityScore = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Fate")
	TArray<ELastNeonDeed> DeedHistory;

	UPROPERTY(BlueprintAssignable, Category = "Fate")
	FOnFateChanged OnFateChanged;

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
};
