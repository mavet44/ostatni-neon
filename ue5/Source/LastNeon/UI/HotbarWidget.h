#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HotbarWidget.generated.h"

class UTextBlock;
class UInventoryComponent;

/** Hotbar na dole ekranu: 8 slotów zasobów/przedmiotów. */
UCLASS()
class LASTNEON_API UHotbarWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;

	UFUNCTION(BlueprintCallable, Category = "HUD")
	void RefreshFromInventory(UInventoryComponent* Inventory);

protected:
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> HotbarText;

private:
	TArray<TObjectPtr<UTextBlock>> SlotTexts;
};
