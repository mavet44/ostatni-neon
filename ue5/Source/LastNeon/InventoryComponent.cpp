#include "InventoryComponent.h"

UInventoryComponent::UInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	Hotbar.SetNum(8);
}

void UInventoryComponent::AddResource(ELastNeonResource Resource, int32 Amount)
{
	if (Amount <= 0)
	{
		return;
	}
	int32& Count = Resources.FindOrAdd(Resource);
	Count += Amount;
	RefreshHotbarFromResources();
	OnInventoryChanged.Broadcast();
}

bool UInventoryComponent::ConsumeResource(ELastNeonResource Resource, int32 Amount)
{
	int32* Count = Resources.Find(Resource);
	if (!Count || *Count < Amount)
	{
		return false;
	}
	*Count -= Amount;
	RefreshHotbarFromResources();
	OnInventoryChanged.Broadcast();
	return true;
}

int32 UInventoryComponent::GetResourceCount(ELastNeonResource Resource) const
{
	const int32* Count = Resources.Find(Resource);
	return Count ? *Count : 0;
}

void UInventoryComponent::SelectHotbarSlot(int32 Index)
{
	SelectedHotbarIndex = FMath::Clamp(Index, 0, Hotbar.Num() - 1);
	OnInventoryChanged.Broadcast();
}

FLastNeonItemSlot UInventoryComponent::GetSelectedSlot() const
{
	if (Hotbar.IsValidIndex(SelectedHotbarIndex))
	{
		return Hotbar[SelectedHotbarIndex];
	}
	return FLastNeonItemSlot();
}

void UInventoryComponent::RefreshHotbarFromResources()
{
	// Hotbar pokazuje zasoby w stałej kolejności enum; puste sloty są nieaktywne.
	int32 SlotIndex = 0;
	for (int32 i = 0; i <= static_cast<int32>(ELastNeonResource::Coins) && SlotIndex < Hotbar.Num(); ++i)
	{
		const ELastNeonResource Resource = static_cast<ELastNeonResource>(i);
		const int32 Count = GetResourceCount(Resource);
		Hotbar[SlotIndex].Resource = Resource;
		Hotbar[SlotIndex].Count = Count;
		Hotbar[SlotIndex].bOccupied = Count > 0;
		SlotIndex++;
	}
}
