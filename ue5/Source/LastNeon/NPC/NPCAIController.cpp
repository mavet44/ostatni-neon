#include "NPC/NPCAIController.h"
#include "NPC/NPCCharacter.h"
#include "NPC/NPCPsychologyComponent.h"
#include "NPC/ReputationSubsystem.h"
#include "SurvivalComponent.h"
#include "World/WorldMapSubsystem.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "TimerManager.h"

ANPCAIController::ANPCAIController()
{
	PrimaryActorTick.bCanEverTick = false;
}

void ANPCAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	NPC = Cast<ANPCCharacter>(InPawn);
	if (NPC.IsValid())
	{
		WorkTarget = NPC->HomeLocation;
		GetWorldTimerManager().SetTimer(DecisionTimer, this, &ANPCAIController::DecisionTick, 0.25f, true);
	}
}

void ANPCAIController::OnUnPossess()
{
	GetWorldTimerManager().ClearTimer(DecisionTimer);
	Super::OnUnPossess();
}

void ANPCAIController::SetState(ENPCState NewState)
{
	if (CurrentState != NewState)
	{
		CurrentState = NewState;
		bStateGesturePlayed = false;
		ApplyStateSpeed();
		if (NPC.IsValid())
		{
			OnNPCStateChanged.Broadcast(NPC.Get(), NewState);
		}
	}
}

void ANPCAIController::ApplyStateSpeed()
{
	if (!NPC.IsValid())
	{
		return;
	}
	UCharacterMovementComponent* Movement = NPC->GetCharacterMovement();
	switch (CurrentState)
	{
	case ENPCState::Flee:			Movement->MaxWalkSpeed = NPC->SprintSpeed * 1.05f; break;
	case ENPCState::Alert:			Movement->MaxWalkSpeed = NPC->SprintSpeed; break;
	case ENPCState::Defend:			Movement->MaxWalkSpeed = NPC->SprintSpeed; break;
	case ENPCState::Hunt:			Movement->MaxWalkSpeed = NPC->SprintSpeed; break;
	case ENPCState::Confront:		Movement->MaxWalkSpeed = NPC->WalkSpeed * 1.2f; break;
	case ENPCState::Help:			Movement->MaxWalkSpeed = NPC->WalkSpeed * 1.1f; break;
	case ENPCState::Work:			Movement->MaxWalkSpeed = NPC->WalkSpeed * 0.6f; break;
	case ENPCState::Talk:
	case ENPCState::RefuseTrade:
	default:						Movement->MaxWalkSpeed = NPC->WalkSpeed; break;
	}
}

AActor* ANPCAIController::FindNearestPlayer() const
{
	if (!NPC.IsValid())
	{
		return nullptr;
	}

	AActor* Nearest = nullptr;
	float NearestDistance = FLT_MAX;

	if (AGameStateBase* GameState = GetWorld()->GetGameState())
	{
		for (APlayerState* PlayerState : GameState->PlayerArray)
		{
			APawn* Pawn = PlayerState ? PlayerState->GetPawn() : nullptr;
			if (!Pawn)
			{
				continue;
			}
			const float Distance = FVector::Dist(Pawn->GetActorLocation(), NPC->GetActorLocation());
			if (Distance < NearestDistance)
			{
				NearestDistance = Distance;
				Nearest = Pawn;
			}
		}
	}
	if (!Nearest)
	{
		Nearest = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0);
	}
	return Nearest;
}

bool ANPCAIController::CanPerceivePlayer(AActor* Player) const
{
	if (!NPC.IsValid() || !Player)
	{
		return false;
	}
	const FVector NPCLocation = NPC->GetActorLocation() + FVector(0.0f, 0.0f, 60.0f);
	const FVector PlayerLocation = Player->GetActorLocation() + FVector(0.0f, 0.0f, 60.0f);
	if (FVector::Dist(NPCLocation, PlayerLocation) > SightRadius)
	{
		return false;
	}

	FHitResult Hit;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(NPC.Get());
	const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Hit, NPCLocation, PlayerLocation, ECC_Visibility, Params);
	return !bBlocked || Hit.GetActor() == Player;
}

ELastNeonRegion ANPCAIController::GetCurrentRegion() const
{
	if (!NPC.IsValid())
	{
		return ELastNeonRegion::BielskoBiala;
	}
	if (UWorldMapSubsystem* WorldMap = GetWorld()->GetSubsystem<UWorldMapSubsystem>())
	{
		return WorldMap->GetRegionAtLocation(NPC->GetActorLocation());
	}
	return NPC->HomeRegion;
}

void ANPCAIController::FaceActor(AActor* Target)
{
	if (!NPC.IsValid() || !Target)
	{
		return;
	}
	SetFocus(Target);
	const FVector Direction = (Target->GetActorLocation() - NPC->GetActorLocation()).GetSafeNormal2D();
	if (!Direction.IsNearlyZero())
	{
		const FRotator TargetRotation(0.0f, Direction.Rotation().Yaw, 0.0f);
		const FRotator SmoothRotation = FMath::RInterpTo(NPC->GetActorRotation(), TargetRotation, 0.25f, 6.0f);
		NPC->SetActorRotation(SmoothRotation);
	}
}

void ANPCAIController::PlayGestureThrottled(ENPCGesture Gesture, float CooldownSeconds)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastGestureTime < CooldownSeconds)
	{
		return;
	}
	LastGestureTime = Now;
	NPC->PlayGesture(Gesture);
}

void ANPCAIController::PickWorkTarget()
{
	const FVector Home = NPC->HomeLocation;
	if (UNavigationSystemV1* NavSystem = UNavigationSystemV1::GetCurrent(GetWorld()))
	{
		FNavLocation NavLocation;
		if (NavSystem->GetRandomReachablePointInRadius(Home, WorkRadius, NavLocation))
		{
			WorkTarget = NavLocation.Location;
			bHasWorkTarget = true;
			return;
		}
	}
	// Brak navmesha w pobliżu: cel geometryczny (ruch może się nie udać).
	WorkTarget = Home + FVector(FMath::FRandRange(-WorkRadius, WorkRadius), FMath::FRandRange(-WorkRadius, WorkRadius), 0.0f);
	bHasWorkTarget = true;
}

void ANPCAIController::TryStrike(AActor* Target)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastStrikeTime < AttackCooldown)
	{
		return;
	}
	LastStrikeTime = Now;
	FaceActor(Target);
	if (USurvivalComponent* TargetSurvival = Target->FindComponentByClass<USurvivalComponent>())
	{
		TargetSurvival->ApplyDamage(NPC->MeleeDamage);
		// NPC atakuje: zabicie go w tej walce to samoobrona gracza.
		NPC->NotifyDealtDamage(Target);
	}
}

void ANPCAIController::TryHealPlayer(AActor* Player)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastHealTime < 2.0f)
	{
		return;
	}
	USurvivalComponent* PlayerSurvival = Player->FindComponentByClass<USurvivalComponent>();
	if (!PlayerSurvival || PlayerSurvival->GetHealthPercent() >= 0.95f)
	{
		return;
	}
	// Leczenie medyka kosztuje manę; bez many medyk tylko opatruje gestem.
	if (NPC->SurvivalComponent && NPC->SurvivalComponent->SpendMana(3.0f))
	{
		LastHealTime = Now;
		PlayerSurvival->Heal(6.0f);
	}
}

void ANPCAIController::WorkTick(float Now)
{
	SetState(ENPCState::Work);
	SetFocus(nullptr);

	const float HomeDistance = FVector::Dist(NPC->GetActorLocation(), NPC->HomeLocation);
	if (HomeDistance > WorkRadius * 1.8f)
	{
		// Po ucieczce/alarmie NPC wraca do domu, zanim wróci do pracy.
		MoveToLocation(NPC->HomeLocation, 80.0f);
		bHasWorkTarget = false;
		return;
	}

	if (Now < WorkPauseEndTime)
	{
		return; // praca w miejscu (postój przy punkcie pracy)
	}

	if (!bHasWorkTarget || FVector::Dist(NPC->GetActorLocation(), WorkTarget) < 100.0f)
	{
		if (FMath::FRand() < 0.45f)
		{
			WorkPauseEndTime = Now + FMath::FRandRange(3.0f, 7.0f);
			StopMovement();
			bHasWorkTarget = false;
		}
		else
		{
			PickWorkTarget();
			MoveToLocation(WorkTarget, 60.0f);
		}
	}
}

void ANPCAIController::TalkTick(AActor* Player, float PlayerDistance, bool bApproach)
{
	SetState(ENPCState::Talk);
	FaceActor(Player);

	if (PlayerDistance > TalkRange)
	{
		if (bApproach)
		{
			MoveToActor(Player, TalkRange * 0.85f);
		}
		else
		{
			// Handlarz nie opuszcza straganu: wraca do domu i czeka na klienta.
			if (FVector::Dist(NPC->GetActorLocation(), NPC->HomeLocation) > 120.0f)
			{
				MoveToLocation(NPC->HomeLocation, 60.0f);
			}
			else
			{
				StopMovement();
			}
		}
		return;
	}

	StopMovement();
	if (!bStateGesturePlayed)
	{
		bStateGesturePlayed = true;
		PlayGestureThrottled(ENPCGesture::Bow, 1.0f);
	}
}

void ANPCAIController::HelpTick(AActor* Player, float PlayerDistance, float Now)
{
	SetState(ENPCState::Help);
	FaceActor(Player);

	if (PlayerDistance > HelpRange + 40.0f)
	{
		MoveToActor(Player, HelpRange * 0.85f);
		return;
	}

	StopMovement();
	PlayGestureThrottled(NPC->Role == ENPCRole::Healer ? ENPCGesture::KneelHelp : ENPCGesture::Wave, 6.0f);
	if (NPC->Role == ENPCRole::Healer)
	{
		TryHealPlayer(Player);
	}
	(void)Now;
}

void ANPCAIController::FleeTick(AActor* Threat)
{
	SetState(ENPCState::Flee);
	SetFocus(nullptr);

	if (!bStateGesturePlayed)
	{
		bStateGesturePlayed = true;
		PlayGestureThrottled(ENPCGesture::StepBack, 1.0f);
	}

	// Schronienie = dom, gdy dom jest dalej od zagrożenia niż NPC;
	// inaczej ucieczka prosto od zagrożenia.
	const FVector NPCLocation = NPC->GetActorLocation();
	const FVector ThreatLocation = Threat->GetActorLocation();
	const bool bHomeIsSafer = FVector::Dist(NPC->HomeLocation, ThreatLocation) > FVector::Dist(NPCLocation, ThreatLocation);
	if (bHomeIsSafer && FVector::Dist(NPCLocation, NPC->HomeLocation) > 120.0f)
	{
		MoveToLocation(NPC->HomeLocation, 80.0f);
	}
	else
	{
		const FVector Away = (NPCLocation - ThreatLocation).GetSafeNormal2D();
		MoveToLocation(NPCLocation + Away * 1000.0f, 60.0f);
	}
}

void ANPCAIController::AlertTick(AActor* Player, const FString& PlayerName)
{
	SetState(ENPCState::Alert);
	FaceActor(Player);

	if (bAlertDelivered)
	{
		FleeTick(Player);
		return;
	}

	ANPCCharacter* Guard = nullptr;
	if (UGameInstance* GameInstance = GetWorld()->GetGameInstance())
	{
		if (UReputationSubsystem* Reputation = GameInstance->GetSubsystem<UReputationSubsystem>())
		{
			Guard = Reputation->FindNearestGuard(NPC->GetActorLocation(), GuardSearchRadius);
		}
	}

	if (Guard && Guard != NPC.Get())
	{
		if (FVector::Dist(Guard->GetActorLocation(), NPC->GetActorLocation()) > 260.0f)
		{
			MoveToActor(Guard, 200.0f);
		}
		else
		{
			// Alarm dostarczony: strażnik wie o winnym, NPC wycofuje się do domu.
			Guard->RaiseAlarm(PlayerName);
			bAlertDelivered = true;
			FleeTick(Player);
		}
		return;
	}

	// Brak strażnika w zasięgu: krzyk alarmuje sąsiadów, potem ucieczka.
	if (!bShouted)
	{
		bShouted = true;
		NPC->ShoutAlarm(PlayerName);
	}
	bAlertDelivered = true;
	FleeTick(Player);
}

void ANPCAIController::ConfrontTick(AActor* Player, float PlayerDistance, float Now)
{
	SetState(ENPCState::Confront);
	FaceActor(Player);

	if (PlayerDistance > ConfrontRange + 40.0f)
	{
		MoveToActor(Player, ConfrontRange * 0.9f);
		ConfrontStartTime = -1000.0f;
		return;
	}

	StopMovement();
	if (!bStateGesturePlayed)
	{
		bStateGesturePlayed = true;
		PlayGestureThrottled(ENPCGesture::PointAt, 1.0f);
	}
	if (ConfrontStartTime < 0.0f)
	{
		ConfrontStartTime = Now;
	}

	// Gracz nie odchodzi mimo żądania: strażnik przechodzi do obrony,
	// pozostali wołają straż (alarm) i wycofują się.
	if (Now - ConfrontStartTime > ConfrontPatienceSeconds)
	{
		ConfrontStartTime = -1000.0f;
		if (NPC->Role == ENPCRole::Guard || NPC->Role == ENPCRole::BountyHunter)
		{
			DefendTick(Player, PlayerDistance);
		}
		else
		{
			const FString PlayerName = UReputationSubsystem::ResolvePlayerName(Player);
			AlertTick(Player, PlayerName);
		}
	}
}

void ANPCAIController::DefendTick(AActor* Target, float TargetDistance)
{
	// Ranny i strachliwy NPC ucieka z obrony; odważni walczą dłużej.
	const FNPCPersonality& Personality = NPC->PsychologyComponent->Personality;
	if (NPC->GetHealthPercent() < FleeHealthPercent && Personality.Fearfulness >= 0.55f)
	{
		FleeTick(Target);
		return;
	}

	SetState(ENPCState::Defend);
	FaceActor(Target);
	if (TargetDistance <= AttackRange)
	{
		StopMovement();
		TryStrike(Target);
	}
	else
	{
		MoveToActor(Target, AttackRange * 0.8f);
	}
}

void ANPCAIController::HuntTick(AActor* Player, float PlayerDistance, bool bSeesPlayer)
{
	// Łowca nagród wycofuje się dopiero przy krytycznym zdrowiu.
	if (NPC->GetHealthPercent() < 0.12f)
	{
		FleeTick(Player);
		return;
	}

	SetState(ENPCState::Hunt);
	if (bSeesPlayer && PlayerDistance <= AttackRange)
	{
		StopMovement();
		TryStrike(Player);
	}
	else if (bSeesPlayer)
	{
		MoveToActor(Player, AttackRange * 0.8f);
	}
	else
	{
		// Tropienie z doniesień regionu: łowca zna ostatnią pozycję gracza.
		MoveToLocation(Player->GetActorLocation(), 150.0f);
	}
}

void ANPCAIController::RefuseTradeTick(AActor* Player, float PlayerDistance)
{
	SetState(ENPCState::RefuseTrade);

	if (!bStateGesturePlayed)
	{
		bStateGesturePlayed = true;
		PlayGestureThrottled(ENPCGesture::StepBack, 1.0f);
	}

	// Odwrócenie się od winnego gracza i powrót do domu (handel zamknięty).
	SetFocus(nullptr);
	const FVector Away = (NPC->GetActorLocation() - Player->GetActorLocation()).GetSafeNormal2D();
	if (!Away.IsNearlyZero())
	{
		NPC->SetActorRotation(FRotator(0.0f, Away.Rotation().Yaw, 0.0f));
	}
	if (FVector::Dist(NPC->GetActorLocation(), NPC->HomeLocation) > 120.0f)
	{
		MoveToLocation(NPC->HomeLocation, 60.0f);
	}
	else
	{
		StopMovement();
	}
	(void)PlayerDistance;
}

void ANPCAIController::DecisionTick()
{
	if (!NPC.IsValid() || NPC->IsDead())
	{
		StopMovement();
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	UNPCPsychologyComponent* Psychology = NPC->PsychologyComponent;
	AActor* Player = FindNearestPlayer();
	const float PlayerDistance = Player ? FVector::Dist(Player->GetActorLocation(), NPC->GetActorLocation()) : FLT_MAX;
	const bool bSeesPlayer = Player && CanPerceivePlayer(Player);
	const FString PlayerName = Player ? UReputationSubsystem::ResolvePlayerName(Player) : FString();

	// 1) Atak na NPC: obrona (albo ucieczka rannego strachliwego) ma pierwszeństwo.
	if (NPC->WasRecentlyAttacked(6.0f))
	{
		if (AActor* Attacker = NPC->GetLastAttacker())
		{
			const float AttackerDistance = FVector::Dist(Attacker->GetActorLocation(), NPC->GetActorLocation());
			DefendTick(Attacker, AttackerDistance);
			return;
		}
	}

	// 2) Łowca nagród: aktywna nagroda regionu = polowanie (także bez linii wzroku).
	if (NPC->Role == ENPCRole::BountyHunter && Player)
	{
		bool bBounty = false;
		if (UGameInstance* GameInstance = GetWorld()->GetGameInstance())
		{
			if (UReputationSubsystem* Reputation = GameInstance->GetSubsystem<UReputationSubsystem>())
			{
				bBounty = Reputation->IsBountyActive(PlayerName, NPC->HomeRegion)
					|| Reputation->IsBountyActive(PlayerName, GetCurrentRegion());
			}
		}
		if (bBounty || Psychology->DecideReaction(PlayerName) == ENPCReaction::HuntBounty)
		{
			HuntTick(Player, PlayerDistance, bSeesPlayer);
			return;
		}
	}

	// 3) Gracz poza percepcją: praca wokół domu (flagi alarmu resetują się).
	if (!bSeesPlayer)
	{
		bAlertDelivered = false;
		bShouted = false;
		ConfrontStartTime = -1000.0f;
		WorkTick(Now);
		return;
	}

	// 4) Alarm sąsiada zaostrza reakcję: strażnik konfrontuje,
	//    lojalny woła straż, reszta ucieka.
	ENPCReaction Reaction = Psychology->DecideReaction(PlayerName);
	if (NPC->IsAlarmed() && NPC->AlarmPlayerName == PlayerName)
	{
		if (NPC->Role == ENPCRole::Guard)
		{
			Reaction = ENPCReaction::Confront;
		}
		else if (Psychology->Personality.Loyalty >= 0.7f && Reaction != ENPCReaction::TrustHelp)
		{
			Reaction = ENPCReaction::AlertGuards;
		}
		else if (Reaction == ENPCReaction::PoliteCaution || Reaction == ENPCReaction::RefuseTrade)
		{
			Reaction = ENPCReaction::FearAvoid;
		}
	}

	// 5) Reakcja psychologii -> stan zachowania.
	switch (Reaction)
	{
	case ENPCReaction::TrustHelp:
		HelpTick(Player, PlayerDistance, Now);
		break;
	case ENPCReaction::Welcome:
		// Handlarz czeka przy straganie, pozostali podchodzą do rozmowy.
		TalkTick(Player, PlayerDistance, NPC->Role != ENPCRole::Trader);
		break;
	case ENPCReaction::PoliteCaution:
		TalkTick(Player, PlayerDistance, PlayerDistance <= TalkRange * 1.5f);
		break;
	case ENPCReaction::GreedyTrade:
		TalkTick(Player, PlayerDistance, false);
		break;
	case ENPCReaction::FearAvoid:
		FleeTick(Player);
		break;
	case ENPCReaction::RefuseTrade:
		RefuseTradeTick(Player, PlayerDistance);
		break;
	case ENPCReaction::Confront:
		ConfrontTick(Player, PlayerDistance, Now);
		break;
	case ENPCReaction::AlertGuards:
		AlertTick(Player, PlayerName);
		break;
	case ENPCReaction::HuntBounty:
		HuntTick(Player, PlayerDistance, bSeesPlayer);
		break;
	default:
		WorkTick(Now);
		break;
	}
}
