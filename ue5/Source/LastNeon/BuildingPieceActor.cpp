#include "BuildingPieceActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "DestructionComponent.h"
#include "InventoryComponent.h"
#include "SurvivalComponent.h"
#include "Kismet/GameplayStatics.h"

ABuildingPieceActor::ABuildingPieceActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f; // aura ogniska nie wymaga gęstego ticka

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	RootComponent = MeshComponent;
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);

	DestructionComponent = CreateDefaultSubobject<UDestructionComponent>(TEXT("DestructionComponent"));

	FireLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FireLight"));
	FireLight->SetupAttachment(RootComponent);
	FireLight->SetRelativeLocation(FVector(0.0f, 0.0f, 60.0f));
	FireLight->SetIntensity(0.0f); // włączane tylko dla ogniska
	FireLight->SetLightColor(FColor(255, 170, 80));
	FireLight->SetAttenuationRadius(600.0f);
}

void ABuildingPieceActor::BeginPlay()
{
	Super::BeginPlay();
	if (DestructionComponent)
	{
		DestructionComponent->OnObjectDestroyed.AddDynamic(this, &ABuildingPieceActor::HandleDestroyed);
	}
}

void ABuildingPieceActor::InitializePiece(EBuildingPiece InPieceType)
{
	PieceType = InPieceType;

	float Durability = 100.0f;
	int32 YieldAmount = 1;
	switch (PieceType)
	{
	case EBuildingPiece::Foundation:	Durability = 300.0f;	YieldAmount = 2;	break;
	case EBuildingPiece::Wall:			Durability = 200.0f;	YieldAmount = 1;	break;
	case EBuildingPiece::Roof:			Durability = 150.0f;	YieldAmount = 2;	break;
	case EBuildingPiece::Campfire:		Durability = 80.0f;		YieldAmount = 1;	break;
	case EBuildingPiece::Chest:			Durability = 120.0f;	YieldAmount = 2;	break;
	case EBuildingPiece::Workbench:		Durability = 150.0f;	YieldAmount = 3;	break;
	default:							break;
	}

	if (DestructionComponent)
	{
		DestructionComponent->MaxDurability = Durability;
		DestructionComponent->Durability = Durability;
		// Zniszczenie własnej budowli zwraca część drewna, bez XP i bez winy.
		DestructionComponent->YieldResource = ELastNeonResource::Wood;
		DestructionComponent->YieldAmount = YieldAmount;
		DestructionComponent->bCountsAsGuiltyDeed = false;
	}

	if (IsCampfire())
	{
		if (FireLight)
		{
			FireLight->SetIntensity(1200.0f);
		}
		// Tag "Fire": AI wilków omija ogień (sprawdzany przy wyborze celu).
		Tags.AddUnique(FName(TEXT("Fire")));
	}
	else
	{
		if (FireLight)
		{
			FireLight->SetIntensity(0.0f);
		}
		Tags.Remove(FName(TEXT("Fire")));
	}
}

void ABuildingPieceActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsCampfire())
	{
		ApplyCampfireAura(DeltaSeconds);
	}
}

void ABuildingPieceActor::ApplyCampfireAura(float DeltaSeconds)
{
	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!PlayerPawn)
	{
		return;
	}
	if (FVector::Dist(PlayerPawn->GetActorLocation(), GetActorLocation()) > CampfireAuraRadius)
	{
		return;
	}
	if (USurvivalComponent* Survival = PlayerPawn->FindComponentByClass<USurvivalComponent>())
	{
		if (Survival->IsAlive())
		{
			Survival->Energy = FMath::Clamp(
				Survival->Energy + CampfireEnergyRegenPerSecond * DeltaSeconds,
				0.0f, Survival->MaxEnergy);
		}
	}
}

bool ABuildingPieceActor::CookAndEat(AActor* Character)
{
	if (!IsCampfire() || !Character)
	{
		return false;
	}
	UInventoryComponent* Inventory = Character->FindComponentByClass<UInventoryComponent>();
	USurvivalComponent* Survival = Character->FindComponentByClass<USurvivalComponent>();
	if (!Inventory || !Survival || !Survival->IsAlive())
	{
		return false;
	}
	if (!Inventory->ConsumeResource(ELastNeonResource::Food, 1))
	{
		return false;
	}
	// Ugotowany posiłek syci lepiej niż surowa żywność.
	Survival->Heal(20.0f);
	Survival->Eat(40.0f);
	return true;
}

bool ABuildingPieceActor::Deposit(AActor* Character, ELastNeonResource Resource, int32 Amount)
{
	if (PieceType != EBuildingPiece::Chest || !Character || Amount <= 0)
	{
		return false;
	}
	UInventoryComponent* Inventory = Character->FindComponentByClass<UInventoryComponent>();
	if (!Inventory || !Inventory->ConsumeResource(Resource, Amount))
	{
		return false;
	}
	int32& Stored = StoredResources.FindOrAdd(Resource);
	Stored += Amount;
	return true;
}

bool ABuildingPieceActor::Withdraw(AActor* Character, ELastNeonResource Resource, int32 Amount)
{
	if (PieceType != EBuildingPiece::Chest || !Character || Amount <= 0)
	{
		return false;
	}
	int32* Stored = StoredResources.Find(Resource);
	if (!Stored || *Stored < Amount)
	{
		return false;
	}
	UInventoryComponent* Inventory = Character->FindComponentByClass<UInventoryComponent>();
	if (!Inventory)
	{
		return false;
	}
	*Stored -= Amount;
	Inventory->AddResource(Resource, Amount);
	return true;
}

int32 ABuildingPieceActor::GetStoredCount(ELastNeonResource Resource) const
{
	const int32* Stored = StoredResources.Find(Resource);
	return Stored ? *Stored : 0;
}

void ABuildingPieceActor::HandleDestroyed(AActor* DestroyedObject, AActor* Instigator)
{
	// Skrzynia po zniszczeniu oddaje zawartość temu, kto ją rozbił.
	if (PieceType == EBuildingPiece::Chest && Instigator)
	{
		if (UInventoryComponent* Inventory = Instigator->FindComponentByClass<UInventoryComponent>())
		{
			for (const TPair<ELastNeonResource, int32>& Stored : StoredResources)
			{
				if (Stored.Value > 0)
				{
					Inventory->AddResource(Stored.Key, Stored.Value);
				}
			}
		}
		StoredResources.Reset();
	}
	Destroy();
}
