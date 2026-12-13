#include "Creatures/RuneCrowAIController.h"
#include "Creatures/RuneCrowCharacter.h"
#include "Creatures/NeonWolfCharacter.h"
#include "InventoryComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

ARuneCrowAIController::ARuneCrowAIController()
{
	PrimaryActorTick.bCanEverTick = true; // sterowanie lotem co klatkę
}

void ARuneCrowAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	Crow = Cast<ARuneCrowCharacter>(InPawn);
	if (Crow.IsValid())
	{
		RegionCenter = Crow->GetActorLocation();
		CurrentTarget = RegionCenter + FVector(CircleRadius, 0.0f, CircleHeight);
		LastKnownHealth = Crow->GetHealthPercent();
		GetWorldTimerManager().SetTimer(DecisionTimer, this, &ARuneCrowAIController::DecisionTick, 0.25f, true);
	}
}

void ARuneCrowAIController::OnUnPossess()
{
	GetWorldTimerManager().ClearTimer(DecisionTimer);
	Super::OnUnPossess();
}

void ARuneCrowAIController::SetState(ECrowState NewState)
{
	if (CurrentState != NewState)
	{
		CurrentState = NewState;
		if (NewState != ECrowState::Perch)
		{
			bPerched = false;
		}
	}
}

void ARuneCrowAIController::SteerToward(FVector Target, float DeltaTime)
{
	if (!Crow.IsValid())
	{
		return;
	}

	const FVector ToTarget = Target - Crow->GetActorLocation();
	if (ToTarget.SizeSquared() > 100.0f)
	{
		Crow->AddMovementInput(ToTarget.GetSafeNormal(), 1.0f);
	}

	// Obrót w stronę lotu (komponent ruchu ma wyłączone orientowanie).
	const FVector Velocity = Crow->GetVelocity();
	if (Velocity.SizeSquared() > 100.0f)
	{
		const FRotator TargetRotation = Velocity.Rotation();
		Crow->SetActorRotation(FMath::RInterpTo(Crow->GetActorRotation(), TargetRotation, DeltaTime, 4.0f));
	}
}

void ARuneCrowAIController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!Crow.IsValid() || Crow->IsDead())
	{
		return;
	}

	AActor* Player = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0);

	switch (CurrentState)
	{
	case ECrowState::Circle:
	{
		CircleAngle += DeltaTime * 0.25f;
		CurrentTarget = RegionCenter + FVector(
			FMath::Cos(CircleAngle) * CircleRadius,
			FMath::Sin(CircleAngle) * CircleRadius,
			CircleHeight);
		SteerToward(CurrentTarget, DeltaTime);
		break;
	}
	case ECrowState::Observe:
	{
		if (Player)
		{
			// Krążenie wokół gracza z bezpiecznego dystansu.
			ObserveAngle += DeltaTime * 0.4f;
			CurrentTarget = Player->GetActorLocation() + FVector(
				FMath::Cos(ObserveAngle) * ObserveDistance,
				FMath::Sin(ObserveAngle) * ObserveDistance,
				320.0f);
		}
		SteerToward(CurrentTarget, DeltaTime);
		break;
	}
	case ECrowState::Steal:
	{
		if (Player)
		{
			CurrentTarget = Player->GetActorLocation() + FVector(0.0f, 0.0f, 60.0f);
		}
		SteerToward(CurrentTarget, DeltaTime);
		break;
	}
	case ECrowState::Perch:
	{
		if (bPerched)
		{
			// Odpoczynek: zeruj prędkość i trzymaj pozycję na ruinach
			// (tryb Flying bez wejścia nie opada).
			Crow->GetCharacterMovement()->Velocity = FVector::ZeroVector;
		}
		else
		{
			SteerToward(CurrentTarget, DeltaTime);
		}
		break;
	}
	case ECrowState::Flee:
	{
		SteerToward(CurrentTarget, DeltaTime);
		break;
	}
	}
}

void ARuneCrowAIController::AlertWolves(AActor* Player)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastAlertTime < 10.0f)
	{
		return;
	}
	LastAlertTime = Now;

	TArray<AActor*> Wolves;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), ANeonWolfCharacter::StaticClass(), Wolves);
	for (AActor* Actor : Wolves)
	{
		ANeonWolfCharacter* Wolf = Cast<ANeonWolfCharacter>(Actor);
		if (!Wolf || Wolf->IsDead())
		{
			continue;
		}
		const float CrowToWolf = FVector::Dist(Wolf->GetActorLocation(), Crow->GetActorLocation());
		const float PlayerToWolf = FVector::Dist(Wolf->GetActorLocation(), Player->GetActorLocation());
		if (CrowToWolf <= AlertRadius && PlayerToWolf <= AlertPlayerDistance)
		{
			Wolf->AlertToPlayer(Player->GetActorLocation());
		}
	}
}

void ARuneCrowAIController::TrySteal(AActor* Player)
{
	LastStealTime = GetWorld()->GetTimeSeconds();

	if (UInventoryComponent* Inventory = Player->FindComponentByClass<UInventoryComponent>())
	{
		if (Inventory->ConsumeResource(ELastNeonResource::Food, 1))
		{
			Crow->NotifyFoodStolen(Player);
		}
	}

	// Po próbie kradzieży (udanej lub nie) kruk ucieka na ruiny.
	SetState(ECrowState::Flee);
	StateEndTime = GetWorld()->GetTimeSeconds() + 3.0f;
	const FVector Away = (Crow->GetActorLocation() - Player->GetActorLocation()).GetSafeNormal();
	CurrentTarget = Crow->GetActorLocation() + Away * 1200.0f + FVector(0.0f, 0.0f, 400.0f);
}

AActor* ARuneCrowAIController::FindNearestPerch() const
{
	TArray<AActor*> Perches;
	UGameplayStatics::GetAllActorsWithTag(GetWorld(), FName(TEXT("Perch")), Perches);

	AActor* Nearest = nullptr;
	float NearestDistance = FLT_MAX;
	for (AActor* Perch : Perches)
	{
		const float Distance = FVector::Dist(Perch->GetActorLocation(), Crow->GetActorLocation());
		if (Distance < NearestDistance)
		{
			NearestDistance = Distance;
			Nearest = Perch;
		}
	}
	return Nearest;
}

void ARuneCrowAIController::DecisionTick()
{
	if (!Crow.IsValid() || Crow->IsDead())
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	AActor* Player = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0);
	const float PlayerDistance = Player ? FVector::Dist(Player->GetActorLocation(), Crow->GetActorLocation()) : FLT_MAX;

	// Oberwał = uciekaj.
	const float Health = Crow->GetHealthPercent();
	if (Health < LastKnownHealth)
	{
		LastKnownHealth = Health;
		SetState(ECrowState::Flee);
		StateEndTime = Now + 4.0f;
		CurrentTarget = Crow->GetActorLocation() + FVector(0.0f, 0.0f, 600.0f)
			+ (Player ? (Crow->GetActorLocation() - Player->GetActorLocation()).GetSafeNormal() * 1000.0f : FVector::ZeroVector);
		return;
	}
	LastKnownHealth = Health;

	// Gracz za blisko = ucieczka (poza stanem odpoczynku kruk zrywa się sam).
	if (Player && PlayerDistance < FleeRadius && CurrentState != ECrowState::Flee)
	{
		SetState(ECrowState::Flee);
		StateEndTime = Now + 3.0f;
		CurrentTarget = Crow->GetActorLocation()
			+ (Crow->GetActorLocation() - Player->GetActorLocation()).GetSafeNormal() * 1200.0f
			+ FVector(0.0f, 0.0f, 400.0f);
		return;
	}

	switch (CurrentState)
	{
	case ECrowState::Flee:
	{
		if (Now >= StateEndTime)
		{
			// Po ucieczce kruk szuka ruin do odpoczynku.
			if (AActor* Perch = FindNearestPerch())
			{
				CurrentPerch = Perch;
				CurrentTarget = Perch->GetActorLocation() + FVector(0.0f, 0.0f, 80.0f);
				SetState(ECrowState::Perch);
			}
			else
			{
				SetState(ECrowState::Circle);
			}
		}
		break;
	}
	case ECrowState::Perch:
	{
		if (!bPerched)
		{
			if (FVector::Dist(Crow->GetActorLocation(), CurrentTarget) < 80.0f)
			{
				bPerched = true;
				StateEndTime = Now + PerchRestTime;
			}
		}
		else if (Now >= StateEndTime)
		{
			SetState(ECrowState::Circle);
		}
		break;
	}
	case ECrowState::Steal:
	{
		if (Player && PlayerDistance <= StealRadius)
		{
			TrySteal(Player);
		}
		else if (Now >= StateEndTime)
		{
			// Nie dogonił gracza — wraca do obserwacji.
			SetState(ECrowState::Observe);
		}
		break;
	}
	case ECrowState::Observe:
	{
		if (!Player || PlayerDistance > ObserveRadius * 1.3f)
		{
			SetState(ECrowState::Circle);
			break;
		}

		// Inteligencja kruka: alarmuj wilki i czasem kradnij.
		AlertWolves(Player);
		if (Now - LastStealTime >= StealCooldown && FMath::FRand() < StealChance)
		{
			SetState(ECrowState::Steal);
			StateEndTime = Now + 6.0f;
		}
		break;
	}
	case ECrowState::Circle:
	{
		if (Player && PlayerDistance <= ObserveRadius)
		{
			SetState(ECrowState::Observe);
		}
		else if (FMath::FRand() < 0.02f)
		{
			// Co jakiś czas kruk siada odpocząć na ruinach.
			if (AActor* Perch = FindNearestPerch())
			{
				CurrentPerch = Perch;
				CurrentTarget = Perch->GetActorLocation() + FVector(0.0f, 0.0f, 80.0f);
				SetState(ECrowState::Perch);
			}
		}
		break;
	}
	}
}
