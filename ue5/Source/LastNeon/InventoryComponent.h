#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LastNeonTypes.h"
#include "InventoryComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnInventoryChanged);

/**
 * Ekwipunek zasobów i hotbar gracza.
 * Multiplayer: TMap nie replikuje się w UE5 bezpośrednio, dlatego serwer
 * utrzymuje lustrzaną tablicę ReplicatedResources (TArray<FLastNeonItemSlot>);
 * klient w OnRep odbudowuje z niej Resources i hotbar. Mutacje zasobów
 * wykonuje tylko autorytet (serwer) — klient nie może sam dodać sobie zasobów.
 * Hotbar nie jest replikowany: każdy klient buduje go lokalnie z zasobów.
 */
UCLASS(ClassGroup = (LastNeon), meta = (BlueprintSpawnableComponent))
class LASTNEON_API UInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UInventoryComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Zasoby gracza (źródło prawdy na serwerze; na kliencie odbudowywane z replikacji). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Inventory")
	TMap<ELastNeonResource, int32> Resources;

	/** Lustrzana, replikowana kopia Resources (TMap nie wspiera replikacji). */
	UPROPERTY(ReplicatedUsing = OnRep_ReplicatedResources, Category = "Inventory")
	TArray<FLastNeonItemSlot> ReplicatedResources;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Inventory")
	TArray<FLastNeonItemSlot> Hotbar;

	/** Wybrany slot hotbara: replikowany tylko do właściciela (COND_OwnerOnly). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Replicated, Category = "Inventory")
	int32 SelectedHotbarIndex = 0;

	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FOnInventoryChanged OnInventoryChanged;

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void AddResource(ELastNeonResource Resource, int32 Amount);

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	bool ConsumeResource(ELastNeonResource Resource, int32 Amount);

	UFUNCTION(BlueprintPure, Category = "Inventory")
	int32 GetResourceCount(ELastNeonResource Resource) const;

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void SelectHotbarSlot(int32 Index);

	UFUNCTION(BlueprintPure, Category = "Inventory")
	FLastNeonItemSlot GetSelectedSlot() const;

	/**
	 * Serwer: odśwież lustrzaną tablicę replikacji z Resources.
	 * Wołane po każdej mutacji oraz po wczytaniu zapisu (GameMode).
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void RefreshReplication();

protected:
	/** Klient: zasoby przyszły z serwera — odbuduj mapę i hotbar, odśwież UI. */
	UFUNCTION()
	void OnRep_ReplicatedResources();

	/** Klient -> serwer: prośba o zmianę wybranego slotu hotbara. */
	UFUNCTION(Server, Reliable)
	void ServerSelectHotbarSlot(int32 Index);

private:
	void RefreshHotbarFromResources();

	/** Czy ten komponent ma autorytet sieciowy (serwer lub single-player). */
	bool HasAuthority() const;
};
