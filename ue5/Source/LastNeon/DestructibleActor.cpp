#include "DestructibleActor.h"
#include "Components/StaticMeshComponent.h"
#include "DestructionComponent.h"
#include "TimerManager.h"

ADestructibleActor::ADestructibleActor()
{
	PrimaryActorTick.bCanEverTick = false;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	RootComponent = MeshComponent;
	MeshComponent->SetCollisionProfileName(TEXT("BlockAll"));

	DestructionComponent = CreateDefaultSubobject<UDestructionComponent>(TEXT("DestructionComponent"));
}

void ADestructibleActor::BeginPlay()
{
	Super::BeginPlay();
	DestructionComponent->OnObjectDestroyed.AddDynamic(this, &ADestructibleActor::HandleDestroyed);
}

void ADestructibleActor::HandleDestroyed(AActor* DestroyedObject, AActor* Instigator)
{
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);

	if (RespawnSeconds > 0.0f)
	{
		GetWorldTimerManager().SetTimer(RespawnTimer, this, &ADestructibleActor::Respawn, RespawnSeconds, false);
	}
}

void ADestructibleActor::Respawn()
{
	DestructionComponent->Durability = DestructionComponent->MaxDurability;
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
}
