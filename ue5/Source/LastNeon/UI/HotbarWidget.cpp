#include "UI/HotbarWidget.h"
#include "Components/TextBlock.h"
#include "InventoryComponent.h"

void UHotbarWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SlotTexts.Reset();
	for (int32 i = 0; i < 8; ++i)
	{
		if (UTextBlock* Slot = Cast<UTextBlock>(GetWidgetFromName(FName(*FString::Printf(TEXT("SlotText%d"), i)))))
		{
			SlotTexts.Add(Slot);
		}
	}
}

void UHotbarWidget::RefreshFromInventory(UInventoryComponent* Inventory)
{
	if (!Inventory)
	{
		return;
	}

	for (int32 i = 0; i < SlotTexts.Num() && i < Inventory->Hotbar.Num(); ++i)
	{
		const FLastNeonItemSlot& Slot = Inventory->Hotbar[i];
		const FString Label = Slot.bOccupied
			? FString::Printf(TEXT("%d"), Slot.Count)
			: TEXT("");
		SlotTexts[i]->SetText(FText::FromString(Label));
		SlotTexts[i]->SetColorAndOpacity(i == Inventory->SelectedHotbarIndex
			? FSlateColor(FLinearColor(0.2f, 0.95f, 1.0f))
			: FSlateColor(FLinearColor::White));
	}

	if (HotbarText)
	{
		const FLastNeonItemSlot Selected = Inventory->GetSelectedSlot();
		HotbarText->SetText(FText::FromString(Selected.bOccupied
			? FString::Printf(TEXT("Wybrano: %s x%d"), *UEnum::GetDisplayValueAsText(Selected.Resource).ToString(), Selected.Count)
			: TEXT("")));
	}
}
