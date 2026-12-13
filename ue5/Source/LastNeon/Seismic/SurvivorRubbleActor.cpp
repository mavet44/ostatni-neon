#include "Seismic/SurvivorRubbleActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "DestructionComponent.h"
#include "FateComponent.h"
#include "InventoryComponent.h"
#include "QuestComponent.h"
#include "LastNeonCharacter.h"

ASurvivorRubbleActor::ASurvivorRubbleActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f; // pulsowanie światła pomocy nie wymaga gęstego ticka

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	RootComponent = MeshComponent;
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);

	DestructionComponent = CreateDefaultSubobject<UDestructionComponent>(TEXT("DestructionComponent"));
	DestructionComponent->MaxDurability = 70.0f;
	DestructionComponent->Durability = 70.0f;
	// Łup daje LootRubble — komponent destrukcji sam nic nie wypłaca (YieldAmount 0),
	// a czyn winny rejestruje LootRubble jako LootedRuins, nie DestroyedProperty.
	DestructionComponent->YieldResource = ELastNeonResource::Scrap;
	DestructionComponent->YieldAmount = 0;
	DestructionComponent->bCountsAsGuiltyDeed = false;
	DestructionComponent->QuestTargetName = FName(TEXT("SurvivorRubble"));

	HelpLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("HelpLight"));
	HelpLight->SetupAttachment(RootComponent);
	HelpLight->SetRelativeLocation(FVector(0.0f, 0.0f, 80.0f));
	HelpLight->SetIntensity(600.0f);
	HelpLight->SetLightColor(FColor(255, 210, 120));
	HelpLight->SetAttenuationRadius(700.0f);
}

void ASurvivorRubbleActor::BeginPlay()
{
	Super::BeginPlay();
	if (DestructionComponent)
	{
		DestructionComponent->OnObjectDestroyed.AddDynamic(this, &ASurvivorRubbleActor::HandleRubbleDestroyed);
	}
	if (!bHasSurvivor && HelpLight)
	{
		HelpLight->SetIntensity(0.0f); // bez ocalałego nikt nie woła o pomoc
	}
}

void ASurvivorRubbleActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bResolved || !bHasSurvivor || !HelpLight)
	{
		return;
	}
	// Pulsujące światło: ocalały sygnalizuje swoją pozycję spod gruzów.
	const float Pulse = 500.0f + 350.0f * FMath::Sin(GetWorld()->GetTimeSeconds() * 3.0f);
	HelpLight->SetIntensity(Pulse);
}

void ASurvivorRubbleActor::InitializeRubble(float InMagnitude)
{
	Magnitude = FMath::Clamp(InMagnitude, 1.0f, 9.0f);
	if (DestructionComponent)
	{
		// Silniejszy wstrząs = cięższy gruz (więcej pracy przy plądrowaniu).
		const float Durability = 40.0f + Magnitude * 8.0f;
		DestructionComponent->MaxDurability = Durability;
		DestructionComponent->Durability = Durability;
	}
	if (MeshComponent)
	{
		const float Scale = 0.8f + Magnitude * 0.08f;
		MeshComponent->SetRelativeScale3D(FVector(Scale, Scale, Scale));
	}
}

void ASurvivorRubbleActor::RescueSurvivor(AActor* Rescuer)
{
	if (bResolved || !bHasSurvivor || !Rescuer)
	{
		return;
	}
	bResolved = true;

	// NEON widzi ratunek: czyn RescuedFromRubble (+10 moralności).
	if (UFateComponent* Fate = Rescuer->FindComponentByClass<UFateComponent>())
	{
		Fate->RegisterDeed(ELastNeonDeed::RescuedFromRubble);
	}
	if (UQuestComponent* Quest = Rescuer->FindComponentByClass<UQuestComponent>())
	{
		Quest->NotifySurvivorRescued();
	}
	Destroy();
}

void ASurvivorRubbleActor::LootRubble(AActor* Looter)
{
	if (bResolved || !Looter)
	{
		return;
	}
	bResolved = true;

	if (UInventoryComponent* Inventory = Looter->FindComponentByClass<UInventoryComponent>())
	{
		Inventory->AddResource(ELastNeonResource::Scrap, FMath::RandRange(ScrapYieldMin, ScrapYieldMax));
		if (FMath::FRand() < CoinsChance)
		{
			Inventory->AddResource(ELastNeonResource::Coins, FMath::RandRange(5, 15));
		}
		if (FMath::FRand() < FoodChance)
		{
			Inventory->AddResource(ELastNeonResource::Food, FMath::RandRange(1, 2));
		}
	}

	// NEON widzi plądrowanie ruin z ocalałym: czyn LootedRuins (-8 moralności).
	if (UFateComponent* Fate = Looter->FindComponentByClass<UFateComponent>())
	{
		Fate->RegisterDeed(ELastNeonDeed::LootedRuins);
	}
	Destroy();
}

void ASurvivorRubbleActor::HandleRubbleDestroyed(AActor* DestroyedObject, AActor* Instigator)
{
	if (bResolved)
	{
		return;
	}
	// Gracz rozbił gruz atakiem/zaklęciem = plądrowanie zamiast ratunku.
	if (Instigator && Cast<ALastNeonCharacter>(Instigator))
	{
		LootRubble(Instigator);
		return;
	}
	// Gruz zawalił się doszczętnie z innej przyczyny — ocalały przepada.
	bResolved = true;
	Destroy();
}
