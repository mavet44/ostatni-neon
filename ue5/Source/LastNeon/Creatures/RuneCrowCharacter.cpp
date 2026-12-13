#include "Creatures/RuneCrowCharacter.h"
#include "Creatures/RuneCrowAIController.h"
#include "SurvivalComponent.h"
#include "FateComponent.h"
#include "ProgressionComponent.h"
#include "InventoryComponent.h"
#include "NeonWorldSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

ARuneCrowCharacter::ARuneCrowCharacter()
{
	PrimaryActorTick.bCanEverTick = false;

	GetCapsuleComponent()->InitCapsuleSize(25.0f, 30.0f);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = false; // rotacją steruje kontroler (lot)
	Movement->MaxFlySpeed = FlySpeed;
	Movement->BrakingDecelerationFlying = 800.0f;
	Movement->DefaultLandMovementMode = MOVE_Flying;

	SurvivalComponent = CreateDefaultSubobject<USurvivalComponent>(TEXT("SurvivalComponent"));
	SurvivalComponent->MaxHealth = MaxHealth;
	SurvivalComponent->Health = MaxHealth;
	SurvivalComponent->HungerDecayPerSecond = 0.0f;
	SurvivalComponent->EnergyRegenPerSecond = 0.0f;
	SurvivalComponent->ManaRegenPerSecond = 0.0f;

	AIControllerClass = ARuneCrowAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
}

void ARuneCrowCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Kruk startuje w locie.
	GetCharacterMovement()->SetMovementMode(MOVE_Flying);

	SurvivalComponent->MaxHealth = MaxHealth;
	SurvivalComponent->Health = MaxHealth;
	SurvivalComponent->OnDied.AddDynamic(this, &ARuneCrowCharacter::HandleDeath);
}

float ARuneCrowCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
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

float ARuneCrowCharacter::GetHealthPercent() const
{
	return SurvivalComponent ? SurvivalComponent->GetHealthPercent() : 0.0f;
}

void ARuneCrowCharacter::NotifyFoodStolen(AActor* Victim)
{
	OnFoodStolen.Broadcast(this, Victim);

	// NEON komentuje kradzież — gracz dostaje czytelny komunikat.
	if (UGameInstance* GameInstance = GetWorld()->GetGameInstance())
	{
		if (UNeonWorldSubsystem* Neon = GameInstance->GetSubsystem<UNeonWorldSubsystem>())
		{
			Neon->OnNeonMessage.Broadcast(
				TEXT("Kruk runiczny"),
				TEXT("Kruk runiczny ukradł ci żywność! Pilnuj zapasów przy ruinach."));
		}
	}
}

void ARuneCrowCharacter::RewardKiller(AActor* Killer)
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
		Inventory->AddResource(ELastNeonResource::RuneDust, 1);
	}
}

void ARuneCrowCharacter::HandleDeath()
{
	if (bIsDead)
	{
		return;
	}
	bIsDead = true;

	// Jak przy innych stworzeniach: w becie jednoosobowej nagrodę
	// dostaje gracz 0, gdy brak instigatora z TakeDamage.
	AActor* Killer = LastAttacker.Get();
	// Wolność zabijania: śmierć stworzenia to czyn KilledCreature
	// (karma -1: świat liczy każdą śmierć, NEON widzi i tę).
	if (Killer)
	{
		if (UFateComponent* Fate = Killer->FindComponentByClass<UFateComponent>())
		{
			Fate->RegisterKillDeed(ELastNeonDeed::KilledCreature, TEXT("creature_rune_crow"), TEXT("creature"),
				false, false, false, TEXT("weapon"));
		}
	}
	if (!Killer)
	{
		Killer = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0);
	}
	RewardKiller(Killer);
	OnCrowDied.Broadcast(this, Killer);

	// Martwy kruk spada na ziemię (tryb Walking = grawitacja);
	// kolizja kapsuły zostaje, żeby nie przeleciał przez grunt.
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	SetLifeSpan(10.0f);
}
