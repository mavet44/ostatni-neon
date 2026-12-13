#include "NPC/NPCCharacter.h"
#include "NPC/NPCAIController.h"
#include "NPC/NPCPsychologyComponent.h"
#include "NPC/ReputationSubsystem.h"
#include "SurvivalComponent.h"
#include "MarketComponent.h"
#include "FateComponent.h"
#include "QuestComponent.h"
#include "ContractComponent.h"
#include "NeonWorldSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

ANPCCharacter::ANPCCharacter()
{
	PrimaryActorTick.bCanEverTick = false;

	GetCapsuleComponent()->InitCapsuleSize(34.0f, 88.0f);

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
	// NPC nie głodnieje jak gracz (beta: głód NPC to osobny system obozów).
	SurvivalComponent->HungerDecayPerSecond = 0.0f;

	PsychologyComponent = CreateDefaultSubobject<UNPCPsychologyComponent>(TEXT("PsychologyComponent"));

	AIControllerClass = ANPCAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
}

void ANPCCharacter::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Dom NPC = miejsce postawienia na mapie (edytor); AI pracuje wokół niego.
	if (HomeLocation.IsNearlyZero())
	{
		HomeLocation = GetActorLocation();
	}
}

void ANPCCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (HomeLocation.IsNearlyZero())
	{
		HomeLocation = GetActorLocation();
	}
	if (NPCId.IsNone())
	{
		NPCId = FName(*GetName());
	}
	if (DisplayName.IsEmpty())
	{
		DisplayName = GetNPCRoleDisplayName(Role);
	}

	SurvivalComponent->MaxHealth = MaxHealth;
	SurvivalComponent->Health = MaxHealth;
	SurvivalComponent->OnDied.AddDynamic(this, &ANPCCharacter::HandleDeath);

	PsychologyComponent->InitializePersonality(NPCId, Role);
	EnsureMarketComponent();

	// Zapisany stan psychologii (pamięć czynów) wraca po wczytaniu gry.
	if (UGameInstance* GameInstance = UGameplayStatics::GetGameInstance(this))
	{
		if (UReputationSubsystem* Reputation = GameInstance->GetSubsystem<UReputationSubsystem>())
		{
			FNPCSaveState SavedState;
			if (Reputation->TryGetPendingNPCState(NPCId, SavedState))
			{
				PsychologyComponent->RestoreSaveState(SavedState);
			}
		}
	}
}

void ANPCCharacter::InitializeNPC(FName InNPCId, const FString& InDisplayName, ENPCRole InRole, ELastNeonRegion InHomeRegion)
{
	NPCId = InNPCId;
	DisplayName = InDisplayName.IsEmpty() ? GetNPCRoleDisplayName(InRole) : InDisplayName;
	Role = InRole;
	HomeRegion = InHomeRegion;
	HomeLocation = GetActorLocation();

	PsychologyComponent->InitializePersonality(NPCId, Role);
	EnsureMarketComponent();

	if (UGameInstance* GameInstance = UGameplayStatics::GetGameInstance(this))
	{
		if (UReputationSubsystem* Reputation = GameInstance->GetSubsystem<UReputationSubsystem>())
		{
			FNPCSaveState SavedState;
			if (Reputation->TryGetPendingNPCState(NPCId, SavedState))
			{
				PsychologyComponent->RestoreSaveState(SavedState);
			}
		}
	}
}

void ANPCCharacter::EnsureMarketComponent()
{
	if (Role == ENPCRole::Trader)
	{
		if (!MarketComponent)
		{
			MarketComponent = NewObject<UMarketComponent>(this, TEXT("MarketComponent"));
			AddInstanceComponent(MarketComponent);
			MarketComponent->RegisterComponent();
		}
		MarketComponent->MarketRegion = HomeRegion;
		bHasMarket = true;
	}
	else
	{
		if (MarketComponent)
		{
			MarketComponent->DestroyComponent();
			MarketComponent = nullptr;
		}
		bHasMarket = false;
	}
}

float ANPCCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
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
	LastAttackTime = GetWorld()->GetTimeSeconds();

	// Atak boli i przeraża: emocje rosną od razu, niezależnie od zgłoszenia czynu.
	PsychologyComponent->ApplyEmotionDelta(0.35f, -0.2f, 0.3f, 0.0f);

	// Czyn HarmedSurvivor napastnika trafia do świadków i plotek
	// (throttle w ReportHarmDeed: jedna walka = jedno zgłoszenie na 10 s).
	if (LastAttacker.IsValid())
	{
		ReportHarmDeed(LastAttacker.Get(), false);
	}

	SurvivalComponent->ApplyDamage(DamageAmount);
	return DamageAmount;
}

void ANPCCharacter::ReportHarmDeed(AActor* Attacker, bool bLethal)
{
	if (!Attacker)
	{
		return;
	}
	// Czyny losu dotyczą graczy: atak stworzenia/NPC na NPC nie tworzy
	// reputacji gracza (świat reaguje na czyny graczy, nie na bójki wilków).
	if (!Attacker->FindComponentByClass<UFateComponent>())
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	if (!bLethal && Now - LastHarmReportTime < 10.0f)
	{
		return; // ta sama walka: świadkowie już wiedzą, emocje rosną w TakeDamage
	}
	LastHarmReportTime = Now;

	UGameInstance* GameInstance = UGameplayStatics::GetGameInstance(this);
	UReputationSubsystem* Reputation = GameInstance ? GameInstance->GetSubsystem<UReputationSubsystem>() : nullptr;

	if (bLethal)
	{
		// Śmierć NPC (wolność zabijania): czyn zabójstwa z klasyfikacją
		// niewinny/samoobrona/winny/cel kontraktu trafia do FateComponent,
		// a NEON jako karma rozlicza go w rdzeniu (powrót karmy w czasie,
		// weryfikacja kontraktów). Plotka rusza tylko przy świadkach.
		if (UFateComponent* Fate = Attacker->FindComponentByClass<UFateComponent>())
		{
			const ELastNeonDeed KillDeed = ClassifyKillDeed(Attacker);
			const bool bSelfDefense = KillDeed == ELastNeonDeed::KilledInSelfDefense;
			Fate->RegisterKillDeed(KillDeed, NPCId.ToString(), TEXT("npc"),
				bSelfDefense, false, false, TEXT("weapon"));
			return;
		}
	}

	// Atak nieśmiertelny (albo brak FateComponent): zgłoszenie świadkom
	// bez zmiany prawdziwej moralności — reputacja rośnie od świadków.
	if (Reputation)
	{
		Reputation->OnDeedCommitted(Attacker, ELastNeonDeed::HarmedSurvivor, GetActorLocation());
	}
}

void ANPCCharacter::HandleDeath()
{
	if (bIsDead)
	{
		return;
	}
	bIsDead = true;
	bAlarmed = false;

	AActor* Killer = LastAttacker.Get();
	if (Killer)
	{
		ReportHarmDeed(Killer, true);
	}
	// Konsekwencje śmierci NPC: zamknięty rynek, puste domy, żałoba,
	// przepadłe zadania dawcy; NEON dostraja fabułę (zadania zastępcze).
	ApplyDeathConsequences(Killer);
	OnNPCDied.Broadcast(this, Killer);

	UE_LOG(LogTemp, Log, TEXT("NPC %s (%s) zginął w regionie %s."),
		*DisplayName, *NPCId.ToString(), *GetLastNeonRegionDisplayName(HomeRegion));

	// Zwłoki: bez kolizji i ruchu, despawn po 10 s (animację śmierci ustawia Blueprint).
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	SetLifeSpan(10.0f);
}

void ANPCCharacter::NotifyDealtDamage(AActor* Target)
{
	LastDealtDamageTarget = Target;
	LastDealtDamageTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
}

bool ANPCCharacter::WasAttacking(AActor* Target, float WithinSeconds) const
{
	if (!Target || LastDealtDamageTarget.Get() != Target)
	{
		return false;
	}
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	return Now - LastDealtDamageTime <= WithinSeconds;
}

ELastNeonDeed ANPCCharacter::ClassifyKillDeed(AActor* Killer) const
{
	// Samoobrona: NPC atakował zabójcę w tej walce.
	if (Killer && WasAttacking(Killer))
	{
		return ELastNeonDeed::KilledInSelfDefense;
	}
	// Cel kontraktu łowcy nagród zabójcy.
	if (Killer)
	{
		if (const UContractComponent* Contracts = Killer->FindComponentByClass<UContractComponent>())
		{
			for (const FContract& Contract : Contracts->GetAcceptedContracts())
			{
				if (Contract.Kind == EContractKind::BountyHunter && Contract.TargetId == NPCId.ToString())
				{
					return ELastNeonDeed::KilledBountyTarget;
				}
			}
		}
	}
	// Winny NPC: aktywna nagroda na NPC albo reakcja HuntBounty wobec zabójcy.
	if (UGameInstance* GameInstance = UGameplayStatics::GetGameInstance(this))
	{
		if (UReputationSubsystem* Reputation = GameInstance->GetSubsystem<UReputationSubsystem>())
		{
			if (Reputation->IsBountyActive(NPCId.ToString(), HomeRegion))
			{
				return ELastNeonDeed::KilledGuilty;
			}
		}
	}
	if (Killer && GetReactionForPlayer(Killer) == ENPCReaction::HuntBounty)
	{
		return ELastNeonDeed::KilledGuilty;
	}
	// Domyślnie: zabójstwo niewinnego — ciężki czyn winny (karma -30).
	return ELastNeonDeed::KilledInnocent;
}

void ANPCCharacter::ApplyDeathConsequences(AActor* Killer)
{
	// Zamknięty rynek: handlarz nie żyje, stragan gaśnie.
	if (MarketComponent)
	{
		MarketComponent->SetComponentTickEnabled(false);
		MarketComponent->Deactivate();
	}

	UGameInstance* GameInstance = UGameplayStatics::GetGameInstance(this);
	UReputationSubsystem* Reputation = GameInstance ? GameInstance->GetSubsystem<UReputationSubsystem>() : nullptr;
	if (Reputation)
	{
		// Żałoba sąsiadów: NPC regionu tracą zaufanie i zyskują strach;
		// dom zmarłego zostaje pusty (NPC znika ze świata i zapisów).
		for (ANPCCharacter* Neighbor : Reputation->GetNPCsInRegion(HomeRegion))
		{
			if (Neighbor && Neighbor != this && !Neighbor->IsDead() && Neighbor->PsychologyComponent)
			{
				Neighbor->PsychologyComponent->ApplyEmotionDelta(0.25f, -0.3f, 0.15f, -0.1f);
			}
		}
	}

	// Zadania dawcy przepadają u zabójcy (NEON przydzieli zadanie zastępcze
	// przez OnPlayerKillDeed: zadanie losu / zbadanie śmierci).
	if (Killer)
	{
		if (UQuestComponent* Quests = Killer->FindComponentByClass<UQuestComponent>())
		{
			Quests->FailQuestsFromNPC(NPCId);
		}
	}
}

ENPCReaction ANPCCharacter::GetReactionForPlayer(AActor* Player) const
{
	if (!Player || !PsychologyComponent)
	{
		return ENPCReaction::PoliteCaution;
	}
	return PsychologyComponent->DecideReaction(UReputationSubsystem::ResolvePlayerName(Player));
}

ENPCGesture ANPCCharacter::GetGestureForReaction(ENPCReaction Reaction) const
{
	switch (Reaction)
	{
	case ENPCReaction::Welcome:
		return ENPCGesture::Wave;
	case ENPCReaction::TrustHelp:
		if (Role == ENPCRole::Healer)
		{
			return ENPCGesture::KneelHelp;
		}
		return Role == ENPCRole::Elder ? ENPCGesture::Bow : ENPCGesture::Wave;
	case ENPCReaction::PoliteCaution:
		return ENPCGesture::Bow;
	case ENPCReaction::FearAvoid:
		return ENPCGesture::StepBack;
	case ENPCReaction::RefuseTrade:
		return ENPCGesture::StepBack;
	case ENPCReaction::GreedyTrade:
		return ENPCGesture::Bow;
	case ENPCReaction::Confront:
		return ENPCGesture::PointAt;
	case ENPCReaction::AlertGuards:
		return ENPCGesture::RaiseHands;
	case ENPCReaction::HuntBounty:
		return ENPCGesture::PointAt;
	default:
		return ENPCGesture::Wave;
	}
}

void ANPCCharacter::PlayGesture(ENPCGesture Gesture)
{
	OnGesturePlayed.Broadcast(this, Gesture);
	UE_LOG(LogTemp, Verbose, TEXT("NPC %s: gest %d."), *DisplayName, static_cast<int32>(Gesture));
}

FString ANPCCharacter::Interact(AActor* Player)
{
	if (bIsDead || !Player)
	{
		return FString();
	}

	const FString PlayerName = UReputationSubsystem::ResolvePlayerName(Player);
	const ENPCReaction Reaction = PsychologyComponent->DecideReaction(PlayerName);
	FString Dialogue = PsychologyComponent->GetDialogueLine(PlayerName, true);

	PlayGesture(GetGestureForReaction(Reaction));

	// Medyk ufający czystemu graczowi leczy go przy rozmowie.
	if (Role == ENPCRole::Healer && Reaction == ENPCReaction::TrustHelp)
	{
		if (USurvivalComponent* PlayerSurvival = Player->FindComponentByClass<USurvivalComponent>())
		{
			if (PlayerSurvival->GetHealthPercent() < 1.0f)
			{
				PlayerSurvival->Heal(25.0f);
				Dialogue += TEXT(" (Medyk opatruje twoje rany.)");
			}
		}
	}

	// Schronienie dla czystego gracza (empatyczny NPC).
	if (PsychologyComponent->OffersShelter(PlayerName))
	{
		Dialogue += TEXT(" Możesz zostać przy moim ogniu, jak długo potrzebujesz.");
	}

	// Zadania od NPC: zaufanie dla czystego, odkupienie dla winnego.
	if (UQuestComponent* Quests = Player->FindComponentByClass<UQuestComponent>())
	{
		if (PsychologyComponent->OffersTrustQuest(PlayerName))
		{
			if (Quests->AcceptQuest(TEXT("NPC_Trust_Escort")))
			{
				Dialogue += TEXT(" Pomóż naszym ocalałym — NEON i ludzie cię za to nagrodzą.");
			}
		}
		else if (PsychologyComponent->OffersRedemptionQuest(PlayerName))
		{
			if (Quests->AcceptQuest(TEXT("NPC_Redemption_Return")))
			{
				Dialogue += TEXT(" Zbierz żywność dla potrzebujących i wróć do Domu NEON-a. Tak zaczyna się odkupienie.");
			}
		}
	}

	OnNPCReaction.Broadcast(this, Player, Reaction, Dialogue);
	return Dialogue;
}

void ANPCCharacter::RaiseAlarm(const FString& PlayerName, float DurationSeconds)
{
	if (bIsDead)
	{
		return;
	}
	bAlarmed = true;
	AlarmPlayerName = PlayerName;
	AlarmEndTime = GetWorld()->GetTimeSeconds() + DurationSeconds;
	PsychologyComponent->ApplyEmotionDelta(0.15f, 0.0f, 0.1f, 0.0f);
}

void ANPCCharacter::ShoutAlarm(const FString& PlayerName)
{
	if (bIsDead)
	{
		return;
	}
	RaiseAlarm(PlayerName);
	PlayGesture(ENPCGesture::RaiseHands);
	OnNPCShout.Broadcast(this, PlayerName);

	// Krzyk alarmuje NPC w promieniu: sąsiedzi wiedzą o winnym graczu.
	TArray<AActor*> Actors;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), ANPCCharacter::StaticClass(), Actors);
	for (AActor* Actor : Actors)
	{
		ANPCCharacter* Other = Cast<ANPCCharacter>(Actor);
		if (!Other || Other == this || Other->IsDead())
		{
			continue;
		}
		if (FVector::Dist(Other->GetActorLocation(), GetActorLocation()) <= ShoutRadius)
		{
			Other->RaiseAlarm(PlayerName);
		}
	}

	UE_LOG(LogTemp, Log, TEXT("NPC %s krzyczy alarm o graczu %s."), *DisplayName, *PlayerName);
}

bool ANPCCharacter::IsAlarmed() const
{
	return bAlarmed && GetWorld() && GetWorld()->GetTimeSeconds() < AlarmEndTime;
}

bool ANPCCharacter::WasRecentlyAttacked(float WithinSeconds) const
{
	return GetWorld() && (GetWorld()->GetTimeSeconds() - LastAttackTime) <= WithinSeconds;
}

float ANPCCharacter::GetHealthPercent() const
{
	return SurvivalComponent ? SurvivalComponent->GetHealthPercent() : 0.0f;
}
