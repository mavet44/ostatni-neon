#include "World/BountyBoardActor.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ContractComponent.h"

ABountyBoardActor::ABountyBoardActor()
{
	PrimaryActorTick.bCanEverTick = false;

	BoardMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BoardMesh"));
	RootComponent = BoardMesh;
	BoardMesh->SetCollisionProfileName(TEXT("BlockAll"));

	InteractionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionSphere"));
	InteractionSphere->SetupAttachment(RootComponent);
	InteractionSphere->SetSphereRadius(InteractionRadius);
	InteractionSphere->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
}

void ABountyBoardActor::Interact(AActor* Player)
{
	if (!Player)
	{
		return;
	}
	// Tablica pokazuje świeże kontrakty rdzenia (winni z nagrodami).
	if (UContractComponent* Contracts = Player->FindComponentByClass<UContractComponent>())
	{
		Contracts->RefreshContracts();
	}
	OnBoardOpened.Broadcast(Player);
}
