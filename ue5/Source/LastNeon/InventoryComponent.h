#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LastNeonTypes.h"
#include "InventoryComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnInventoryChanged);

/** Ekwipunek zasobów i hotbar gracza. */
UCLASS(ClassGroup = (LastNeon), meta = (BlueprintSpawnableComponent))
class LASTNEON_API UInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UInventoryComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Inventory")
	TMap<ELastNeonResource, int32> Resources;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Inventory")
	TArray<FLastNeonItemSlot> Hotbar;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Inventory")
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

private:
	void RefreshHotbarFromResources();
};
