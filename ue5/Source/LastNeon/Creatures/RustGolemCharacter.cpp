#include "Creatures/RustGolemCharacter.h"
#include "Creatures/RustGolemAIController.h"
#include "SurvivalComponent.h"
#include "FateComponent.h"
#include "ProgressionComponent.h"
#include "InventoryComponent.h"
#include "QuestComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

ARustGolemCharacter::ARustGolemCharacter()
{
	PrimaryActorTick.bCanEverTick = false;

	GetCapsuleComponent()->InitCapsuleSize(60.0f, 110.0f);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.0f, 120.0f, 0.0f); // golem obraca się powoli
	Movement->MaxWalkSpeed = BaseSpeed;

	SurvivalComponent = CreateDefaultSubobject<USurvivalComponent>(TEXT("SurvivalComponent"));
	SurvivalComponent->MaxHealth = MaxHealth;
	SurvivalComponent->Health = MaxHealth;
	SurvivalComponent->HungerDecayPerSecond = 0.0f;
	SurvivalComponent->EnergyRegenPerSecond = 0.0f;
	SurvivalComponent->ManaRegenPerSecond = 0.0f;

	AIControllerClass = ARustGolemAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
}

void ARustGolemCharacter::BeginPlay()
{
	Super::BeginPlay();

	TerritoryCenter = GetActorLocation();
	SurvivalComponent->MaxHealth = MaxHealth;
	SurvivalComponent->Health = MaxHealth;
	SurvivalComponent->OnDied.AddDynamic(this, &ARustGolemCharacter::HandleDeath);
}

float ARustGolemCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (bIsDead || DamageAmount <= 0.0f)
	{
		return 0.0f;
	}

	if (EventInstigator && EventInstigator->GetPawn())
	{
		LastAttacker = EventInstigator->GetPawn();
	}
	else if (DamageCauser)
	{
		LastAttacker = DamageCauser;
	}

	SurvivalComponent->ApplyDamage(DamageAmount);
	return DamageAmount;
}

float ARustGolemCharacter::GetHealthPercent() const
{
	return SurvivalComponent ? SurvivalComponent->GetHealthPercent() : 0.0f;
}

bool ARustGolemCharacter::PerformSlam()
{
	if (bIsDead)
	{
		return false;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastSlamTime < SlamCooldown)
	{
		return false;
	}
	LastSlamTime = Now;

	// Obrażenia obszarowe: każda postać z SurvivalComponent w promieniu.
	// Skala bety pozwala na proste przeszukanie aktorów; przy większej
	// liczbie stworzeń zamienić na overlap sferyczny.
	TArray<AActor*> Characters;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), ACharacter::StaticClass(), Characters);
	for (AActor* Actor : Characters)
	{
		if (Actor == this)
		{
			continue;
		}
		if (FVector::Dist(Actor->GetActorLocation(), GetActorLocation()) > SlamRadius)
		{
			continue;
		}
		if (USurvivalComponent* TargetSurvival = Actor->FindComponentByClass<USurvivalComponent>())
		{
			TargetSurvival->ApplyDamage(SlamDamage);
		}
	}

	// Wstrząs kamery gracza, jeśli przypisano asset shake'a.
	if (SlamCameraShake)
	{
		if (APlayerController* PlayerController = UGameplayStatics::GetPlayerController(GetWorld(), 0))
		{
			PlayerController->ClientStartCameraShake(SlamCameraShake);
		}
	}

	OnGolemSlam.Broadcast(this);
	return true;
}

void ARustGolemCharacter::RewardKiller(AActor* Killer)
{
	if (!Killer)
	{
		return;
	}
	if (UProgressionComponent* Progression = Killer->FindComponentByClass<UProgressionComponent>())
	{
		Progression->AddXP(XPReward);
	}
	if (UInventoryComponent* Inventory = Killer->FindComponentByClass<UInventoryComponent>())
	{
		if (ScrapReward > 0)
		{
			Inventory->AddResource(ELastNeonResource::Scrap, ScrapReward);
		}
		Inventory->AddResource(ELastNeonResource::NeonShard, 1);
	}
	if (UQuestComponent* Quests = Killer->FindComponentByClass<UQuestComponent>())
	{
		Quests->NotifyCreatureKilled(TEXT("Rdzawy golem"));
	}
}

void ARustGolemCharacter::HandleDeath()
{
	if (bIsDead)
	{
		return;
	}
	bIsDead = true;

	// Jak przy wilku: atak wręcz gracza nie niesie instigatora,
	// więc w becie jednoosobowej nagrodę dostaje gracz 0.
	AActor* Killer = LastAttacker.Get();
	// Wolność zabijania: śmierć stworzenia to czyn KilledCreature
	// (karma -1: świat liczy każdą śmierć, NEON widzi i tę).
	if (Killer)
	{
		if (UFateComponent* Fate = Killer->FindComponentByClass<UFateComponent>())
		{
			Fate->RegisterKillDeed(ELastNeonDeed::KilledCreature, TEXT("creature_rust_golem"), TEXT("creature"),
				false, false, false, TEXT("weapon"));
		}
	}
	if (!Killer)
	{
		Killer = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0);
	}
	RewardKiller(Killer);
	OnGolemDied.Broadcast(this, Killer);

	// Zwalony golem zostaje jako złomowisko-ruina (despawn po 30 s).
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	SetLifeSpan(30.0f);
}
