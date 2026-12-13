#include "InventoryComponent.h"
#include "Net/UnrealNetwork.h"

UInventoryComponent::UInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	Hotbar.SetNum(8);

	// Multiplayer: zasoby replikują się do klientów (lustrzana tablica).
	SetIsReplicatedByDefault(true);
}

bool UInventoryComponent::HasAuthority() const
{
	// W single-playerze właściciel zawsze ma autorytet; na kliencie sieciowym nigdy.
	const AActor* Owner = GetOwner();
	return !Owner || Owner->HasAuthority();
}

void UInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UInventoryComponent, ReplicatedResources);
	// Wybrany slot widzi tylko właściciel (inni gracze nie potrzebują tej informacji).
	DOREPLIFETIME_CONDITION(UInventoryComponent, SelectedHotbarIndex, COND_OwnerOnly);
}

void UInventoryComponent::RefreshReplication()
{
	if (!HasAuthority())
	{
		return;
	}

	// Lustrzana tablica w stałej kolejności enum — deterministyczna i mała (8 zasobów).
	ReplicatedResources.Reset();
	for (int32 i = 0; i <= static_cast<int32>(ELastNeonResource::Coins); ++i)
	{
		const ELastNeonResource Resource = static_cast<ELastNeonResource>(i);
		const int32 Count = GetResourceCount(Resource);
		if (Count > 0)
		{
			FLastNeonItemSlot Slot;
			Slot.Resource = Resource;
			Slot.Count = Count;
			Slot.bOccupied = true;
			ReplicatedResources.Add(Slot);
		}
	}
}

void UInventoryComponent::OnRep_ReplicatedResources()
{
	// Klient: odbuduj mapę zasobów i hotbar z danych serwera.
	Resources.Reset();
	for (const FLastNeonItemSlot& Slot : ReplicatedResources)
	{
		if (Slot.bOccupied && Slot.Count > 0)
		{
			Resources.Add(Slot.Resource, Slot.Count);
		}
	}
	RefreshHotbarFromResources();
	OnInventoryChanged.Broadcast();
}

void UInventoryComponent::AddResource(ELastNeonResource Resource, int32 Amount)
{
	// Zasoby przyznaje tylko serwer (zbieranie, destrukcja, handel walidowane serwerowo).
	if (!HasAuthority() || Amount <= 0)
	{
		return;
	}
	int32& Count = Resources.FindOrAdd(Resource);
	Count += Amount;
	RefreshReplication();
	RefreshHotbarFromResources();
	OnInventoryChanged.Broadcast();
}

bool UInventoryComponent::ConsumeResource(ELastNeonResource Resource, int32 Amount)
{
	if (!HasAuthority() || Amount <= 0)
	{
		return false;
	}
	int32* Count = Resources.Find(Resource);
	if (!Count || *Count < Amount)
	{
		return false;
	}
	*Count -= Amount;
	RefreshReplication();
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
	if (!HasAuthority())
	{
		// Klient: wybór slotu zatwierdza serwer (replikacja COND_OwnerOnly wróci z potwierdzeniem).
		ServerSelectHotbarSlot(Index);
		return;
	}

	SelectedHotbarIndex = FMath::Clamp(Index, 0, Hotbar.Num() - 1);
	OnInventoryChanged.Broadcast();
}

void UInventoryComponent::ServerSelectHotbarSlot_Implementation(int32 Index)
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
