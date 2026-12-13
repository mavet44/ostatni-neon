#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LastNeonTypes.h"
#include "TerrainCrackActor.generated.h"

class UDecalComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UMaterialInterface;
class UStaticMesh;

/**
 * Szczelina terenu po silnym trzęsieniu ziemi (magnituda >= 6).
 *
 * Spawnuje ją SeismicSubsystem wyłącznie w regionie sejsmicznym wstrząsu.
 * Szczelina to decal na gruncie + mesh gruzu; część szczelin jest
 * runiczna — świeci runicznym światłem i pozwala zebrać pył runiczny
 * (CollectRuneDust, klawisz E). Szczeliny znikają po czasie gry
 * (domyślnie 1 dzień gry = 24 h prawdziwego zegara, czwarty wymiar).
 */
UCLASS()
class LASTNEON_API ATerrainCrackActor : public AActor
{
	GENERATED_BODY()

public:
	ATerrainCrackActor();

	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seismic")
	TObjectPtr<UDecalComponent> DecalComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seismic")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	/** Runiczne światło szczeliny (aktywne tylko dla runicznych). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seismic")
	TObjectPtr<UPointLightComponent> RunicLight;

	// --- Assety (przypisywane w Blueprint/konfiguracji; bez nich działa logika) ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic|FX")
	TObjectPtr<UMaterialInterface> DecalMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic|FX")
	TObjectPtr<UMaterialInterface> RunicDecalMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic|FX")
	TObjectPtr<UStaticMesh> RubbleMesh;

	UPROPERTY(BlueprintReadOnly, Category = "Seismic")
	float Magnitude = 6.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Seismic")
	bool bRunic = false;

	/** Ile pyłu runicznego daje runiczna szczelina. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic")
	int32 RuneDustYield = 2;

	/** Czas życia szczeliny w sekundach (domyślnie 1 dzień gry = 24 h). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic")
	float DespawnAfterSeconds = 86400.0f;

	/** Inicjalizuje szczelinę po spawnie: rozmiar z magnitudy, runy, timer znikania. */
	UFUNCTION(BlueprintCallable, Category = "Seismic")
	void InitializeCrack(float InMagnitude, bool bInRunic);

	/**
	 * Zbiera pył runiczny z runicznej szczeliny (tylko runiczne).
	 * Dodaje zasób zbierającemu i usuwa szczelinę. Zwraca false,
	 * gdy szczelina nie jest runiczna albo już została zebrana.
	 */
	UFUNCTION(BlueprintCallable, Category = "Seismic")
	bool CollectRuneDust(AActor* Collector);

	UFUNCTION(BlueprintPure, Category = "Seismic")
	bool IsRunic() const { return bRunic; }

private:
	/** Stosuje wygląd: materiał decala, rozmiar, światło runiczne. */
	void ApplyCrackVisuals();

	bool bInitialized = false;
	bool bCollected = false;
};
