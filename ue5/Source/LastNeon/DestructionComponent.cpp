#include "DestructionComponent.h"
#include "InventoryComponent.h"
#include "FateComponent.h"
#include "Net/UnrealNetwork.h"

UDestructionComponent::UDestructionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// Multiplayer: wytrzymałość widzą klienci; zniszczenie rozstrzyga serwer.
	SetIsReplicatedByDefault(true);
}

void UDestructionComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UDestructionComponent, Durability);
	DOREPLIFETIME(UDestructionComponent, MaxDurability);
}

void UDestructionComponent::OnRep_Durability()
{
	// Klient: miejsce na wizualne uszkodzenia (pęknięcia, dym) według GetDurabilityPercent().
	// Samo zniszczenie (ukrycie aktora, respawn) replikuje aktor właściciel.
}

void UDestructionComponent::ApplyDestructionDamage(float Amount, AActor* Instigator)
{
	// Tylko serwer niszczy obiekty: przyznaje zasoby i rejestruje czyny.
	// Klient zgłasza trafienie przez Server RPC ataku (kolejny etap).
	const AActor* Owner = GetOwner();
	if ((Owner && !Owner->HasAuthority()) || bDestructionHandled || Amount <= 0.0f)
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

void UDestructionComponent::ResetDestruction()
{
	const AActor* Owner = GetOwner();
	if (Owner && !Owner->HasAuthority())
	{
		return;
	}

	Durability = MaxDurability;
	bDestructionHandled = false;
}

void UDestructionComponent::RepairDurability(float Amount)
{
	const AActor* Owner = GetOwner();
	if ((Owner && !Owner->HasAuthority()) || bDestructionHandled || Amount <= 0.0f)
	{
		return; // zniszczonego obiektu nie da się naprawić — trzeba zbudować od nowa
	}
	Durability = FMath::Clamp(Durability + Amount, 0.0f, MaxDurability);
}
