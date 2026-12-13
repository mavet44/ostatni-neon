#include "Creatures/NeonWolfCharacter.h"
#include "Creatures/NeonWolfAIController.h"
#include "SurvivalComponent.h"
#include "FateComponent.h"
#include "ProgressionComponent.h"
#include "InventoryComponent.h"
#include "QuestComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

ANeonWolfCharacter::ANeonWolfCharacter()
{
	PrimaryActorTick.bCanEverTick = false;

	GetCapsuleComponent()->InitCapsuleSize(40.0f, 45.0f);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.0f, 360.0f, 0.0f);
	Movement->MaxWalkSpeed = WalkSpeed;

	SurvivalComponent = CreateDefaultSubobject<USurvivalComponent>(TEXT("SurvivalComponent"));
	SurvivalComponent->MaxHealth = MaxHealth;
	SurvivalComponent->Health = MaxHealth;
	// Wilk nie głodnieje ani nie regeneruje many jak gracz.
	SurvivalComponent->HungerDecayPerSecond = 0.0f;
	SurvivalComponent->EnergyRegenPerSecond = 0.0f;
	SurvivalComponent->ManaRegenPerSecond = 0.0f;

	EyeGlowLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("EyeGlowLight"));
	EyeGlowLight->SetupAttachment(GetMesh());
	EyeGlowLight->SetRelativeLocation(FVector(60.0f, 0.0f, 30.0f));
	EyeGlowLight->SetLightColor(FColor(0, 255, 220));
	EyeGlowLight->SetIntensity(120.0f);
	EyeGlowLight->SetAttenuationRadius(180.0f);
	EyeGlowLight->SetCastShadows(false);

	AIControllerClass = ANeonWolfAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
}

void ANeonWolfCharacter::BeginPlay()
{
	Super::BeginPlay();

	SurvivalComponent->MaxHealth = MaxHealth;
	SurvivalComponent->Health = MaxHealth;
	SurvivalComponent->OnDied.AddDynamic(this, &ANeonWolfCharacter::HandleDeath);
}

float ANeonWolfCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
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

	// Zaatakowany wilk wie, gdzie jest napastnik.
	if (LastAttacker.IsValid())
	{
		AlertToPlayer(LastAttacker->GetActorLocation());
	}

	SurvivalComponent->ApplyDamage(DamageAmount);
	return DamageAmount;
}

void ANeonWolfCharacter::AlertToPlayer(FVector PlayerLocation)
{
	if (bIsDead)
	{
		return;
	}
	bAlerted = true;
	AlertLocation = PlayerLocation;
	AlertEndTime = GetWorld()->GetTimeSeconds() + 12.0f;
}

float ANeonWolfCharacter::GetHealthPercent() const
{
	return SurvivalComponent ? SurvivalComponent->GetHealthPercent() : 0.0f;
}

void ANeonWolfCharacter::RewardKiller(AActor* Killer)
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
		if (FoodReward > 0)
		{
			Inventory->AddResource(ELastNeonResource::Food, FoodReward);
		}
		if (FMath::FRand() < NeonShardChance)
		{
			Inventory->AddResource(ELastNeonResource::NeonShard, 1);
		}
	}
	if (UQuestComponent* Quests = Killer->FindComponentByClass<UQuestComponent>())
	{
		Quests->NotifyCreatureKilled(TEXT("Neonowy wilk"));
	}
}

void ANeonWolfCharacter::HandleDeath()
{
	if (bIsDead)
	{
		return;
	}
	bIsDead = true;
	bAlerted = false;

	// Zabójca: ostatni napastnik z TakeDamage; atak wręcz gracza idzie przez
	// SurvivalComponent bez instigatora, więc w becie jednoosobowej
	// nagrodę dostaje gracz 0. Multiplayer: przekazywać instigatora.
	AActor* Killer = LastAttacker.Get();
	// Wolność zabijania: śmierć stworzenia to czyn KilledCreature
	// (karma -1: świat liczy każdą śmierć, NEON widzi i tę).
	if (Killer)
	{
		if (UFateComponent* Fate = Killer->FindComponentByClass<UFateComponent>())
		{
			Fate->RegisterKillDeed(ELastNeonDeed::KilledCreature, TEXT("creature_neon_wolf"), TEXT("creature"),
				false, false, false, TEXT("weapon"));
		}
	}
	if (!Killer)
	{
		Killer = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0);
	}
	RewardKiller(Killer);
	OnWolfDied.Broadcast(this, Killer);

	// Zwłoki: bez kolizji i ruchu, poświata gaśnie, despawn po 8 s.
	// Ragdoll/animację śmierci ustawia Blueprint mesha.
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	EyeGlowLight->SetIntensity(0.0f);
	SetLifeSpan(8.0f);
}
