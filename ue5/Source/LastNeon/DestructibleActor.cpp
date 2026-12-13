#include "DestructibleActor.h"
#include "Components/StaticMeshComponent.h"
#include "DestructionComponent.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"

ADestructibleActor::ADestructibleActor()
{
	PrimaryActorTick.bCanEverTick = false;

	// Multiplayer: obiekty świata istnieją u wszystkich graczy; statyczne — bez ruchu.
	SetReplicates(true);
	SetReplicateMovement(false);

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	RootComponent = MeshComponent;
	MeshComponent->SetCollisionProfileName(TEXT("BlockAll"));

	DestructionComponent = CreateDefaultSubobject<UDestructionComponent>(TEXT("DestructionComponent"));
}

void ADestructibleActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ADestructibleActor, bDestroyedState);
}

void ADestructibleActor::BeginPlay()
{
	Super::BeginPlay();
	DestructionComponent->OnObjectDestroyed.AddDynamic(this, &ADestructibleActor::HandleDestroyed);

	// Klient dołączający po zniszczeniu obiektu: zastosuj bieżący stan od razu.
	if (!HasAuthority())
	{
		ApplyDestroyedState();
	}
}

void ADestructibleActor::ApplyDestroyedState()
{
	SetActorHiddenInGame(bDestroyedState);
	SetActorEnableCollision(!bDestroyedState);
}

void ADestructibleActor::OnRep_DestroyedState()
{
	ApplyDestroyedState();
}

void ADestructibleActor::HandleDestroyed(AActor* DestroyedObject, AActor* Instigator)
{
	// Delegat destrukcji odpala się tylko na serwerze (ApplyDestructionDamage
	// ma strażnika autorytetu); klienci reagują przez OnRep_DestroyedState.
	if (!HasAuthority())
	{
		return;
	}

	bDestroyedState = true;
	ApplyDestroyedState();

	if (RespawnSeconds > 0.0f)
	{
		GetWorldTimerManager().SetTimer(RespawnTimer, this, &ADestructibleActor::Respawn, RespawnSeconds, false);
	}
}

void ADestructibleActor::Respawn()
{
	if (!HasAuthority())
	{
		return;
	}

	DestructionComponent->ResetDestruction();
	bDestroyedState = false;
	ApplyDestroyedState();
}
