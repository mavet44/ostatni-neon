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

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	TObjectPtr<UDestructionComponent> DestructionComponent;

	/** Światło ogniska (aktywne tylko dla Campfire). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	TObjectPtr<UPointLightComponent> FireLight;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Building")
	EBuildingPiece PieceType = EBuildingPiece::Foundation;

	/** Promień aury ogniska (regeneracja energii). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building")
	float CampfireAuraRadius = 400.0f;

	/** Dodatkowa regeneracja energii na sekundę przy ognisku. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building")
	float CampfireEnergyRegenPerSecond = 6.0f;

	/** Zawartość skrzyni (tylko Chest). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Building")
	TMap<ELastNeonResource, int32> StoredResources;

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

private:
	/** Zniszczenie budowli: skrzynia oddaje zawartość niszczącemu. */
	UFUNCTION()
	void HandleDestroyed(AActor* DestroyedObject, AActor* Instigator);

	void ApplyCampfireAura(float DeltaSeconds);

	float AuraCheckTimer = 0.0f;
};
