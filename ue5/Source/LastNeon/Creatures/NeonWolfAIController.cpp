#include "Creatures/NeonWolfAIController.h"
#include "Creatures/NeonWolfCharacter.h"
#include "FateComponent.h"
#include "SurvivalComponent.h"
#include "NeonWorldSubsystem.h"
#include "WeatherSubsystem.h"
#include "Emergent/EmergentSubsystem.h"
#include "World/WorldMapSubsystem.h"
#include "QPY/SpatialProgramSubsystem.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "TimerManager.h"

ANeonWolfAIController::ANeonWolfAIController()
{
	PrimaryActorTick.bCanEverTick = false;
}

void ANeonWolfAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	Wolf = Cast<ANeonWolfCharacter>(InPawn);
	if (Wolf.IsValid())
	{
		HomeLocation = Wolf->GetActorLocation();
		WanderTarget = HomeLocation;
		GetWorldTimerManager().SetTimer(DecisionTimer, this, &ANeonWolfAIController::DecisionTick, 0.25f, true);
	}
}

void ANeonWolfAIController::OnUnPossess()
{
	GetWorldTimerManager().ClearTimer(DecisionTimer);
	Super::OnUnPossess();
}

void ANeonWolfAIController::SetState(EWolfState NewState)
{
	if (CurrentState != NewState)
	{
		CurrentState = NewState;
		ApplyStateSpeed();
	}
}

void ANeonWolfAIController::ApplyStateSpeed()
{
	if (!Wolf.IsValid())
	{
		return;
	}
	UCharacterMovementComponent* Movement = Wolf->GetCharacterMovement();
	switch (CurrentState)
	{
	case EWolfState::Attack:	Movement->MaxWalkSpeed = Wolf->SprintSpeed; break;
	case EWolfState::Flee:		Movement->MaxWalkSpeed = Wolf->SprintSpeed * 1.1f; break;
	case EWolfState::Regroup:	Movement->MaxWalkSpeed = Wolf->SprintSpeed; break;
	case EWolfState::Stalk:		Movement->MaxWalkSpeed = Wolf->WalkSpeed * 1.2f; break;
	case EWolfState::Wander:	Movement->MaxWalkSpeed = Wolf->WalkSpeed * 0.6f; break;
	case EWolfState::Idle:
	default:					Movement->MaxWalkSpeed = Wolf->WalkSpeed; break;
	}
}

ANeonWolfCharacter* ANeonWolfAIController::FindPackLeader() const
{
	if (!Wolf.IsValid())
	{
		return nullptr;
	}

	TArray<AActor*> Wolves;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), ANeonWolfCharacter::StaticClass(), Wolves);

	ANeonWolfCharacter* Leader = Wolf.Get();
	float BestHealth = Wolf->GetHealthPercent();
	for (AActor* Actor : Wolves)
	{
		ANeonWolfCharacter* Other = Cast<ANeonWolfCharacter>(Actor);
		if (!Other || Other->IsDead())
		{
			continue;
		}
		if (FVector::Dist(Other->GetActorLocation(), Wolf->GetActorLocation()) > PackRadius)
		{
			continue;
		}
		const float Health = Other->GetHealthPercent();
		if (Health > BestHealth || (Health == BestHealth && Other->GetUniqueID() < Leader->GetUniqueID()))
		{
			Leader = Other;
			BestHealth = Health;
		}
	}
	return Leader;
}

float ANeonWolfAIController::ComputeAggression(AActor* Player) const
{
	float Aggression = BaseAggression;

	// Los gracza: winnego świat atakuje chętniej.
	if (Player)
	{
		if (UFateComponent* Fate = Player->FindComponentByClass<UFateComponent>())
		{
			Aggression *= Fate->GetCreatureAggressionMultiplier();
		}
	}

	// Noc: wilk śmielszy.
	if (UGameInstance* GameInstance = GetWorld()->GetGameInstance())
	{
		if (UNeonWorldSubsystem* Neon = GameInstance->GetSubsystem<UNeonWorldSubsystem>())
		{
			if (Neon->IsNight())
			{
				Aggression *= 1.5f;
			}
		}
	}

	// Pogoda: burza neonowa pobudza stworzenia.
	if (UWeatherSubsystem* Weather = GetWorld()->GetSubsystem<UWeatherSubsystem>())
	{
		Aggression *= Weather->GetCreatureActivityMultiplier();
	}

	// Emergencja: burza x stado x noc -> nocne polowania (bez skryptu).
	if (UEmergentSubsystem* Emergent = GetWorld()->GetSubsystem<UEmergentSubsystem>())
	{
		ELastNeonRegion WolfRegion = ELastNeonRegion::BielskoBiala;
		if (UWorldMapSubsystem* WorldMap = GetWorld()->GetSubsystem<UWorldMapSubsystem>())
		{
			WolfRegion = WorldMap->GetRegionAtLocation(GetPawn() ? GetPawn()->GetActorLocation() : FVector::ZeroVector);
		}
		Aggression *= Emergent->GetWolfAggressionMultiplier(WolfRegion);
	}

	return Aggression;
}

bool ANeonWolfAIController::CanPerceivePlayer(AActor* Player, float EffectiveSightRadius) const
{
	if (!Wolf.IsValid() || !Player)
	{
		return false;
	}
	const FVector WolfLocation = Wolf->GetActorLocation() + FVector(0.0f, 0.0f, 40.0f);
	const FVector PlayerLocation = Player->GetActorLocation() + FVector(0.0f, 0.0f, 40.0f);
	if (FVector::Dist(WolfLocation, PlayerLocation) > EffectiveSightRadius)
	{
		return false;
	}

	FHitResult Hit;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(Wolf.Get());
	const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Hit, WolfLocation, PlayerLocation, ECC_Visibility, Params);
	return !bBlocked || Hit.GetActor() == Player;
}

AActor* ANeonWolfAIController::FindFearSource() const
{
	if (!Wolf.IsValid())
	{
		return nullptr;
	}

	AActor* Nearest = nullptr;
	float NearestDistance = FleeRadius;
	for (const FName Tag : { FName(TEXT("Fire")), FName(TEXT("NeonLight")) })
	{
		TArray<AActor*> Tagged;
		UGameplayStatics::GetAllActorsWithTag(GetWorld(), Tag, Tagged);
		for (AActor* Actor : Tagged)
		{
			const float Distance = FVector::Dist(Actor->GetActorLocation(), Wolf->GetActorLocation());
			if (Distance < NearestDistance)
			{
				NearestDistance = Distance;
				Nearest = Actor;
			}
		}
	}
	return Nearest;
}

void ANeonWolfAIController::FleeFrom(FVector ThreatLocation)
{
	SetState(EWolfState::Flee);
	const FVector Away = (Wolf->GetActorLocation() - ThreatLocation).GetSafeNormal2D();
	const FVector FleeTarget = Wolf->GetActorLocation() + Away * 900.0f;
	MoveToLocation(FleeTarget, 60.0f);
}

bool ANeonWolfAIController::TryGetQPYMigrationTarget(FVector& OutTarget) const
{
	if (!Wolf.IsValid() || !GetWorld())
	{
		return false;
	}
	USpatialProgramSubsystem* QPY = GetWorld()->GetSubsystem<USpatialProgramSubsystem>();
	if (!QPY)
	{
		return false;
	}
	FVector Waypoint = FVector::ZeroVector;
	if (!QPY->GetMigrationWaypoint(TEXT("Neonowy wilk"), Wolf->GetActorLocation(), Waypoint))
	{
		return false;
	}
	// Punkt trasy QPY rzutujemy na navmesh, żeby wilk szedł po terenie.
	if (UNavigationSystemV1* NavSystem = UNavigationSystemV1::GetCurrent(GetWorld()))
	{
		FNavLocation NavLocation;
		if (NavSystem->ProjectPointToNavigation(Waypoint, NavLocation, FVector(20000.0f, 20000.0f, 50000.0f)))
		{
			OutTarget = NavLocation.Location;
			return true;
		}
	}
	OutTarget = Waypoint;
	return true;
}

void ANeonWolfAIController::PickWanderTarget()
{
	// QPY SPATIAL: aktywna ścieżka migracji prowadzi stado przez regiony.
	FVector MigrationTarget = FVector::ZeroVector;
	if (TryGetQPYMigrationTarget(MigrationTarget))
	{
		WanderTarget = MigrationTarget;
		bHasWanderTarget = true;
		return;
	}
	if (UNavigationSystemV1* NavSystem = UNavigationSystemV1::GetCurrent(GetWorld()))
	{
		FNavLocation NavLocation;
		if (NavSystem->GetRandomReachablePointInRadius(HomeLocation, WanderRadius, NavLocation))
		{
			WanderTarget = NavLocation.Location;
			bHasWanderTarget = true;
			return;
		}
	}
	// Brak navmesha w pobliżu: cel geometryczny (ruch może się nie udać).
	WanderTarget = HomeLocation + FVector(FMath::FRandRange(-WanderRadius, WanderRadius), FMath::FRandRange(-WanderRadius, WanderRadius), 0.0f);
	bHasWanderTarget = true;
}

void ANeonWolfAIController::TryBite(AActor* Player)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastBiteTime < AttackCooldown)
	{
		return;
	}
	LastBiteTime = Now;
	if (USurvivalComponent* PlayerSurvival = Player->FindComponentByClass<USurvivalComponent>())
	{
		PlayerSurvival->ApplyDamage(Wolf->MeleeDamage);
	}
}

void ANeonWolfAIController::DecisionTick()
{
	if (!Wolf.IsValid() || Wolf->IsDead())
	{
		StopMovement();
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	AActor* Player = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0);

	// 1) Strach przed ogniem i silnym neonem ma pierwszeństwo (ognisko odstrasza).
	if (AActor* FearSource = FindFearSource())
	{
		FleeFrom(FearSource->GetActorLocation());
		return;
	}

	// 2) Percepcja gracza z agresją efektywną.
	const float Aggression = ComputeAggression(Player);
	const float EffectiveSight = SightRadius * FMath::Clamp(Aggression, 0.4f, 2.0f);
	const bool bSeesPlayer = Player && CanPerceivePlayer(Player, EffectiveSight);
	const float PlayerDistance = Player ? FVector::Dist(Player->GetActorLocation(), Wolf->GetActorLocation()) : FLT_MAX;

	// 3) Ranny wilk ucieka od gracza.
	if (bSeesPlayer && Wolf->GetHealthPercent() < FleeHealthPercent)
	{
		FleeFrom(Player->GetActorLocation());
		return;
	}

	// 4) Alarm kruka: ruszaj w stronę gracza, nawet bez bezpośredniej percepcji.
	if (Wolf->bAlerted)
	{
		if (Now > Wolf->AlertEndTime)
		{
			Wolf->bAlerted = false;
		}
		else if (!bSeesPlayer)
		{
			SetState(EWolfState::Stalk);
			MoveToLocation(Wolf->AlertLocation, 120.0f);
			return;
		}
	}

	// 5) Gracz w zasięgu wzroku: atak albo skradanie zależnie od agresji.
	if (bSeesPlayer)
	{
		if (Aggression >= AttackAggressionThreshold || Wolf->bAlerted)
		{
			SetState(EWolfState::Attack);
			if (PlayerDistance <= AttackRange)
			{
				StopMovement();
				TryBite(Player);
			}
			else
			{
				MoveToActor(Player, AttackRange * 0.8f);
			}
		}
		else
		{
			SetState(EWolfState::Stalk);
			// Trzymaj dystans obserwacji; podchodź tylko, gdy gracz się oddali.
			if (PlayerDistance > StalkDistance + 150.0f)
			{
				const FVector Direction = (Wolf->GetActorLocation() - Player->GetActorLocation()).GetSafeNormal2D();
				MoveToLocation(Player->GetActorLocation() + Direction * StalkDistance, 60.0f);
			}
			else
			{
				StopMovement();
			}
		}
		return;
	}

	// 6) Stado: nie-lider wraca do lidera, gdy się oddalił.
	if (ANeonWolfCharacter* Leader = FindPackLeader())
	{
		if (Leader != Wolf.Get() && FVector::Dist(Leader->GetActorLocation(), Wolf->GetActorLocation()) > RegroupDistance)
		{
			SetState(EWolfState::Regroup);
			MoveToActor(Leader, 220.0f);
			return;
		}
	}

	// 7) Migracja QPY: ścieżka geometryczna NEON-a prowadzi stado,
	// gdy nie ma zagrożenia ani gracza w zasięgu percepcji.
	FVector MigrationTarget = FVector::ZeroVector;
	if (TryGetQPYMigrationTarget(MigrationTarget))
	{
		if (!bHasWanderTarget || FVector::Dist(WanderTarget, MigrationTarget) > 5000.0f)
		{
			WanderTarget = MigrationTarget;
			bHasWanderTarget = true;
		}
		if (FVector::Dist(Wolf->GetActorLocation(), WanderTarget) > 300.0f)
		{
			SetState(EWolfState::Wander);
			MoveToLocation(WanderTarget, 120.0f);
			return;
		}
		bHasWanderTarget = false;
	}

	// 8) Spokój: wędrówka wokół domu z przerwami na spoczynek.
	if (CurrentState == EWolfState::Idle)
	{
		if (Now < IdleEndTime)
		{
			return;
		}
		PickWanderTarget();
		SetState(EWolfState::Wander);
		MoveToLocation(WanderTarget, 60.0f);
		return;
	}

	if (!bHasWanderTarget || FVector::Dist(Wolf->GetActorLocation(), WanderTarget) < 120.0f)
	{
		if (FMath::FRand() < 0.4f)
		{
			SetState(EWolfState::Idle);
			IdleEndTime = Now + FMath::FRandRange(2.0f, 5.0f);
			StopMovement();
		}
		else
		{
			PickWanderTarget();
			SetState(EWolfState::Wander);
			MoveToLocation(WanderTarget, 60.0f);
		}
	}
	else if (CurrentState != EWolfState::Wander)
	{
		SetState(EWolfState::Wander);
		MoveToLocation(WanderTarget, 60.0f);
	}
}
