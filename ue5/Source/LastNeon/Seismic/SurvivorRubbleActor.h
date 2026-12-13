#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LastNeonTypes.h"
#include "SurvivorRubbleActor.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UDestructionComponent;

/**
 * Gruzowisko z ocalałym po trzęsieniu ziemi.
 *
 * Spawnuje je SeismicSubsystem tylko w regionie sejsmicznym wstrząsu.
 * Gracz ma wybór, który widzi NEON:
 *  - RATUNEK (klawisz E): RescueSurvivor — czyn RescuedFromRubble (+10),
 *    postęp zadań ratunkowych (NotifySurvivorRescued),
 *  - PLĄDROWANIE (zniszczenie gruzu atakiem): LootRubble — zasoby,
 *    ale czyn LootedRuins (-8).
 * Gruz ma UDestructionComponent: zniszczenie go przez gracza
 * (OnObjectDestroyed z instigatorem-graczem) wywołuje plądrowanie.
 */
UCLASS()
class LASTNEON_API ASurvivorRubbleActor : public AActor
{
	GENERATED_BODY()

public:
	ASurvivorRubbleActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seismic")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seismic")
	TObjectPtr<UDestructionComponent> DestructionComponent;

	/** Pulsujące światło wołania o pomoc (ocalały pod gruzami). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seismic")
	TObjectPtr<UPointLightComponent> HelpLight;

	/** Czy pod gruzami jest ocalały (false = samo gruzowisko do plądrowania). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic")
	bool bHasSurvivor = true;

	UPROPERTY(BlueprintReadOnly, Category = "Seismic")
	float Magnitude = 5.0f;

	// --- Łup z plądrowania ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic")
	int32 ScrapYieldMin = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic")
	int32 ScrapYieldMax = 6;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic")
	float CoinsChance = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic")
	float FoodChance = 0.4f;

	/** Inicjalizuje gruzowisko po spawnie: wytrzymałość i skala z magnitudy. */
	UFUNCTION(BlueprintCallable, Category = "Seismic")
	void InitializeRubble(float InMagnitude);

	/**
	 * Ratuje ocalałego spod gruzów: czyn RescuedFromRubble u NEON-a,
	 * postęp zadań ratunkowych, gruzowisko znika.
	 */
	UFUNCTION(BlueprintCallable, Category = "Seismic")
	void RescueSurvivor(AActor* Rescuer);

	/**
	 * Plądruje gruzowisko: losowe zasoby (złom, monety, żywność),
	 * ale czyn LootedRuins u NEON-a. Gruzowisko znika.
	 */
	UFUNCTION(BlueprintCallable, Category = "Seismic")
	void LootRubble(AActor* Looter);

	UFUNCTION(BlueprintPure, Category = "Seismic")
	bool IsResolved() const { return bResolved; }

private:
	/** Gruz zniszczony: gracz plądruje, inne zniszczenie grzebie ocalałego. */
	UFUNCTION()
	void HandleRubbleDestroyed(AActor* DestroyedObject, AActor* Instigator);

	/** Ratunek albo plądrowanie już nastąpiło — gruzowisko nie działa drugi raz. */
	bool bResolved = false;
};
