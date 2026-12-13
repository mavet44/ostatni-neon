#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LastNeonTypes.h"
#include "BuildingTypes.h"
#include "BuildingPieceActor.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UDestructionComponent;

/**
 * Postawiony element budowli gracza.
 * Mesh ustawiany w Blueprintach potomnych (WBP/BP per typ).
 * Budowle są zniszczalne (DestructionComponent) — zwracają część zasobów.
 * Ognisko świeci, odstrasza wilki (tag "Fire"), regeneruje energię
 * i pozwala gotować. Skrzynia przechowuje zasoby. Stół warsztatowy
 * odblokowuje zaawansowany crafting.
 */
UCLASS()
class LASTNEON_API ABuildingPieceActor : public AActor
{
	GENERATED_BODY()

public:
	ABuildingPieceActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	TObjectPtr<UDestructionComponent> DestructionComponent;

	/** Światło ogniska (aktywne tylko dla Campfire). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	TObjectPtr<UPointLightComponent> FireLight;

	/** Typ elementu: replikowany — klienci odtwarzają wygląd (światło ogniska, tagi). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, ReplicatedUsing = OnRep_PieceType, Category = "Building")
	EBuildingPiece PieceType = EBuildingPiece::Foundation;

	/** Promień aury ogniska (regeneracja energii). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building")
	float CampfireAuraRadius = 400.0f;

	/** Dodatkowa regeneracja energii na sekundę przy ognisku. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building")
	float CampfireEnergyRegenPerSecond = 6.0f;

	/** Zawartość skrzyni (tylko Chest). Źródło prawdy na serwerze. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Building")
	TMap<ELastNeonResource, int32> StoredResources;

	/**
	 * Lustrzana, replikowana kopia StoredResources (TMap nie replikuje się
	 * w UE5 bezpośrednio). Klient odbudowuje z niej mapę w OnRep.
	 */
	UPROPERTY(ReplicatedUsing = OnRep_ReplicatedStoredResources, Category = "Building")
	TArray<FLastNeonItemSlot> ReplicatedStoredResources;

	/** Ustawia typ elementu: wytrzymałość, zwrot zasobów, światło ogniska. */
	UFUNCTION(BlueprintCallable, Category = "Building")
	void InitializePiece(EBuildingPiece InPieceType);

	UFUNCTION(BlueprintPure, Category = "Building")
	EBuildingPiece GetPieceType() const { return PieceType; }

	UFUNCTION(BlueprintPure, Category = "Building")
	bool IsCampfire() const { return PieceType == EBuildingPiece::Campfire; }

	UFUNCTION(BlueprintPure, Category = "Building")
	bool IsWorkbench() const { return PieceType == EBuildingPiece::Workbench; }

	/** Gotowanie przy ognisku: 1 żywności -> +20 zdrowia i +40 głodu. */
	UFUNCTION(BlueprintCallable, Category = "Building")
	bool CookAndEat(AActor* Character);

	/** Wkłada zasoby gracza do skrzyni. */
	UFUNCTION(BlueprintCallable, Category = "Building")
	bool Deposit(AActor* Character, ELastNeonResource Resource, int32 Amount);

	/** Wyjmuje zasoby ze skrzyni do ekwipunku gracza. */
	UFUNCTION(BlueprintCallable, Category = "Building")
	bool Withdraw(AActor* Character, ELastNeonResource Resource, int32 Amount);

	UFUNCTION(BlueprintPure, Category = "Building")
	int32 GetStoredCount(ELastNeonResource Resource) const;

	// --- Trwałość domu: naprawy i wzmocnienia antysejsmiczne ---

	/**
	 * Poziom wzmocnienia antysejsmicznego 0-3 (fundamenty wzmacniane,
	 * runy stabilizujące). Dom gracza nie ma być budowany co chwilę
	 * od nowa: wzmocnienia i naprawy chronią go przed wstrząsami.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Replicated, Category = "Building|Seismic")
	int32 ReinforcementLevel = 0;

	/** Mnożnik obrażeń sejsmicznych: poziom 0=1.0, 1=0.75, 2=0.55, 3=0.35. */
	UFUNCTION(BlueprintPure, Category = "Building|Seismic")
	float GetSeismicDamageMultiplier() const;

	/** Integralność strukturalna 0-1 (wytrzymałość / maks. wytrzymałość). */
	UFUNCTION(BlueprintPure, Category = "Building|Seismic")
	float GetStructuralIntegrityPercent() const;

	/**
	 * Obrażenia strukturalne od trzęsienia ziemi (reguła trwałości domu):
	 * obrażenia są stopniowe — pojedynczy wstrząs zadaje maks. 40% maks.
	 * wytrzymałości. Całkowite zawalenie tylko przy magnitudzie >= 8
	 * i słabej budowli (brak wzmocnień i integralność < 30%).
	 * W regionach bezpiecznych SeismicSubsystem w ogóle nie zadaje
	 * obrażeń — dom jest tam w pełni bezpieczny.
	 */
	UFUNCTION(BlueprintCallable, Category = "Building|Seismic")
	void ApplySeismicStructuralDamage(float Magnitude, float RawDamage);

	/** Koszt naprawy do pełnej wytrzymałości: 30% kosztu budowy * udział uszkodzeń. */
	UFUNCTION(BlueprintPure, Category = "Building|Seismic")
	TMap<ELastNeonResource, int32> GetRepairCost(AActor* Character) const;

	/** Naprawia budowlę do pełnej wytrzymałości (koszt: 30% budowy, proporcjonalnie do uszkodzeń). */
	UFUNCTION(BlueprintCallable, Category = "Building|Seismic")
	bool RepairBuilding(AActor* Character);

	/** Koszt kolejnego poziomu wzmocnienia antysejsmicznego (pusty = maks. poziom). */
	UFUNCTION(BlueprintPure, Category = "Building|Seismic")
	TMap<ELastNeonResource, int32> GetReinforcementCost() const;

	/** Dokupuje wzmocnienie antysejsmiczne: +25% maks. wytrzymałości i mniejsze obrażenia sejsmiczne. */
	UFUNCTION(BlueprintCallable, Category = "Building|Seismic")
	bool AddReinforcement(AActor* Character);

protected:
	/** Klient: typ elementu przyszedł z serwera — odtwórz wygląd (ognisko, tagi). */
	UFUNCTION()
	void OnRep_PieceType();

	/** Klient: zawartość skrzyni przyszła z serwera — odbuduj mapę. */
	UFUNCTION()
	void OnRep_ReplicatedStoredResources();

private:
	/** Zniszczenie budowli: skrzynia oddaje zawartość niszczącemu. */
	UFUNCTION()
	void HandleDestroyed(AActor* DestroyedObject, AActor* Instigator);

	void ApplyCampfireAura(float DeltaSeconds);

	/** Wygląd zależny od typu: światło ogniska i tag "Fire" (serwer i klienci). */
	void ApplyPieceVisuals();

	/** Serwer: odśwież lustrzaną tablicę replikacji z StoredResources. */
	void RefreshStoredReplication();

	float AuraCheckTimer = 0.0f;

	/** Bazowa maks. wytrzymałość bez wzmocnień (InitializePiece). */
	float BaseMaxDurability = 100.0f;
};
