#include "Creatures/RustGolemAIController.h"
#include "Creatures/RustGolemCharacter.h"
#include "WeatherSubsystem.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

ARustGolemAIController::ARustGolemAIController()
{
	PrimaryActorTick.bCanEverTick = false;
}

void ARustGolemAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	Golem = Cast<ARustGolemCharacter>(InPawn);
	if (Golem.IsValid())
	{
		GetWorldTimerManager().SetTimer(DecisionTimer, this, &ARustGolemAIController::DecisionTick, 0.25f, true);
	}
}

void ARustGolemAIController::OnUnPossess()
{
	GetWorldTimerManager().ClearTimer(DecisionTimer);
	Super::OnUnPossess();
}

void ARustGolemAIController::SetState(EGolemState NewState)
{
	CurrentState = NewState;
}

bool ARustGolemAIController::CanPerceivePlayer(AActor* Player) const
{
	if (!Golem.IsValid() || !Player)
	{
		return false;
	}
	const FVector GolemLocation = Golem->GetActorLocation() + FVector(0.0f, 0.0f, 120.0f);
	const FVector PlayerLocation = Player->GetActorLocation() + FVector(0.0f, 0.0f, 40.0f);
	if (FVector::Dist(GolemLocation, PlayerLocation) > SightRadius)
	{
		return false;
	}

	FHitResult Hit;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(Golem.Get());
	const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Hit, GolemLocation, PlayerLocation, ECC_Visibility, Params);
	return !bBlocked || Hit.GetActor() == Player;
}

void ARustGolemAIController::UpdateSpeedFromWeather()
{
	if (!Golem.IsValid())
	{
		return;
	}
	float Speed = Golem->BaseSpeed;
	if (UWeatherSubsystem* Weather = GetWorld()->GetSubsystem<UWeatherSubsystem>())
	{
		// Zimą zardzewiałe stawy sztywnieją: prędkość *0.7.
		// Obrażeń od zimna golem nie dostaje (cecha „wytrzymałość",
		// ColdResistance) — pogoda w ogóle nie obraża stworzeń.
		if (Weather->GetTemperature(Golem->Region) < 0.0f)
		{
			Speed *= WinterSpeedMultiplier;
		}
	}
	Golem->GetCharacterMovement()->MaxWalkSpeed = Speed;
}

void ARustGolemAIController::DecisionTick()
{
	if (!Golem.IsValid() || Golem->IsDead())
	{
		StopMovement();
		return;
	}

	UpdateSpeedFromWeather();

	const float Now = GetWorld()->GetTimeSeconds();
	const FVector TerritoryCenter = Golem->GetTerritoryCenter();
	const float DistanceFromHome = FVector::Dist(Golem->GetActorLocation(), TerritoryCenter);

	AActor* Player = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0);
	const bool bPlayerOnTerritory = Player
		&& FVector::Dist(Player->GetActorLocation(), TerritoryCenter) <= TerritoryRadius;
	const bool bSeesPlayer = bPlayerOnTerritory && CanPerceivePlayer(Player);

	// Po slamie golem stoi chwilę (animacja uderzenia).
	if (CurrentState == EGolemState::Slam)
	{
		if (Now < SlamEndTime)
		{
			StopMovement();
			return;
		}
		SetState(EGolemState::Chase);
	}

	if (bSeesPlayer)
	{
		const float PlayerDistance = FVector::Dist(Player->GetActorLocation(), Golem->GetActorLocation());
		if (PlayerDistance <= SlamRange)
		{
			StopMovement();
			if (Golem->PerformSlam())
			{
				SetState(EGolemState::Slam);
				SlamEndTime = Now + SlamRecoveryTime;
			}
		}
		else
		{
			SetState(EGolemState::Chase);
			MoveToActor(Player, SlamRange * 0.8f);
		}
		return;
	}

	// Gracz poza terytorium albo niewidoczny: wróć i czuwaj.
	// Golem nie goni poza terytorium i nie ucieka przed światłem.
	if (DistanceFromHome > 150.0f)
	{
		SetState(EGolemState::ReturnHome);
		MoveToLocation(TerritoryCenter, 80.0f);
	}
	else
	{
		SetState(EGolemState::Idle);
		StopMovement();
	}
}
