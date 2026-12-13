#include "DestructionComponent.h"
#include "InventoryComponent.h"
#include "FateComponent.h"

UDestructionComponent::UDestructionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UDestructionComponent::ApplyDestructionDamage(float Amount, AActor* Instigator)
{
	if (bDestructionHandled || Amount <= 0.0f)
	{
		return;
	}

	Durability = FMath::Max(0.0f, Durability - Amount);
	if (!IsDestroyed())
	{
		return;
	}

	bDestructionHandled = true;

	// Zasoby dla niszczącego — bez XP (zasada gry).
	if (Instigator)
	{
		if (UInventoryComponent* Inventory = Instigator->FindComponentByClass<UInventoryComponent>())
		{
			Inventory->AddResource(YieldResource, YieldAmount);
		}

		if (bCountsAsGuiltyDeed)
		{
			if (UFateComponent* Fate = Instigator->FindComponentByClass<UFateComponent>())
			{
				Fate->RegisterDeed(ELastNeonDeed::DestroyedProperty);
			}
		}
	}

	OnObjectDestroyed.Broadcast(GetOwner(), Instigator);
}
