#include "World/GuildHideoutActor.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ContractComponent.h"
#include "InventoryComponent.h"
#include "WeaponComponent.h"

AGuildHideoutActor::AGuildHideoutActor()
{
	PrimaryActorTick.bCanEverTick = false;

	HideoutMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HideoutMesh"));
	RootComponent = HideoutMesh;
	HideoutMesh->SetCollisionProfileName(TEXT("BlockAll"));

	InteractionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionSphere"));
	InteractionSphere->SetupAttachment(RootComponent);
	InteractionSphere->SetSphereRadius(InteractionRadius);
	InteractionSphere->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
}

void AGuildHideoutActor::Interact(AActor* Player)
{
	if (!Player)
	{
		return;
	}
	if (UContractComponent* Contracts = Player->FindComponentByClass<UContractComponent>())
	{
		Contracts->RefreshContracts();
	}
	OnHideoutOpened.Broadcast(Player);
}

bool AGuildHideoutActor::BuyPoison(AActor* Player, EPoisonType PoisonType)
{
	if (!Player || PoisonType == EPoisonType::None)
	{
		return false;
	}
	UInventoryComponent* Inventory = Player->FindComponentByClass<UInventoryComponent>();
	UWeaponComponent* Weapons = Player->FindComponentByClass<UWeaponComponent>();
	if (!Inventory || !Weapons)
	{
		return false;
	}
	const int32 Price = PoisonType == EPoisonType::RunePoison ? 90 : PoisonType == EPoisonType::Strong ? 60 : 30;
	if (!Inventory->ConsumeResource(ELastNeonResource::Coins, Price))
	{
		return false;
	}
	Weapons->PoisonCounts.FindOrAdd(PoisonType) += 1;
	return true;
}

bool AGuildHideoutActor::IsPlayerProtected(AActor* Player) const
{
	if (!Player)
	{
		return false;
	}
	if (const UContractComponent* Contracts = Player->FindComponentByClass<UContractComponent>())
	{
		const FCareerState Career = Contracts->GetCareer();
		return Career.bHideoutAccess && Career.bFalseIdentity;
	}
	return false;
}
