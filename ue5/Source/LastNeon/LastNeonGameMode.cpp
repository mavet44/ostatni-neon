#include "LastNeonGameMode.h"
#include "LastNeonCharacter.h"
#include "LastNeonPlayerController.h"
#include "LastNeonHUD.h"
#include "EchoCompanionActor.h"
#include "PlayerAccountSubsystem.h"
#include "NeonWorldSubsystem.h"
#include "LastNeonSaveGame.h"
#include "SurvivalComponent.h"
#include "ProgressionComponent.h"
#include "FateComponent.h"
#include "InventoryComponent.h"
#include "QuestComponent.h"
#include "CraftingComponent.h"
#include "NPC/ReputationSubsystem.h"
#include "WeatherSubsystem.h"
#include "World/WorldMapSubsystem.h"
#include "World/WorldMapTypes.h"
#include "GameFramework/PlayerStart.h"
#include "LastNeonPlayerState.h"
#include "LastNeonGameSession.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

ALastNeonGameMode::ALastNeonGameMode()
{
	DefaultPawnClass = ALastNeonCharacter::StaticClass();
	HUDClass = ALastNeonHUD::StaticClass();
	EchoCompanionClass = AEchoCompanionActor::StaticClass();

	// Multiplayer: stan gracza i sesja sieciowa Last Neon.
	PlayerControllerClass = ALastNeonPlayerController::StaticClass(); // komendy admina (NeonEarthquake)
	PlayerStateClass = ALastNeonPlayerState::StaticClass();
	GameSessionClass = ALastNeonGameSession::StaticClass();
}

void ALastNeonGameMode::BeginPlay()
{
	Super::BeginPlay();

	// Stabilne 30 FPS.
	if (IConsoleVariable* MaxFPSCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS")))
	{
		MaxFPSCVar->Set(TargetFrameRate);
	}

	// Adres rdzenia NEON-a ustalamy przed startem zegara świata.
	// GameMode istnieje tylko na serwerze/single-playerze, więc z rdzeniem
	// łączy się wyłącznie serwer gry — klienci nie mają do niego dostępu.
	ApplyNeonCoreEndpoint();

	if (IsRunningDedicatedServer())
	{
		UE_LOG(LogTemp, Log, TEXT("LastNeon: serwer dedykowany — start zegara świata i połączenie z rdzeniem NEON-a."));
	}

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UNeonWorldSubsystem* Neon = GI->GetSubsystem<UNeonWorldSubsystem>())
		{
			Neon->StartWorldClock();
		}
	}
}

void ALastNeonGameMode::ApplyNeonCoreEndpoint()
{
	// Priorytet: linia komend (-NeonCore=...) > właściwość GameMode > domyślny adres podsystemu.
	FString Endpoint = NeonCoreEndpointOverride;
	FString CommandLineEndpoint;
	if (FParse::Value(FCommandLine::Get(), TEXT("NeonCore="), CommandLineEndpoint) && !CommandLineEndpoint.IsEmpty())
	{
		Endpoint = CommandLineEndpoint;
	}

	if (Endpoint.IsEmpty())
	{
		return;
	}

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UNeonWorldSubsystem* Neon = GI->GetSubsystem<UNeonWorldSubsystem>())
		{
			Neon->NeonCoreEndpoint = Endpoint;
			UE_LOG(LogTemp, Log, TEXT("LastNeon: rdzeń NEON-a pod adresem %s (łączy się tylko serwer gry)."), *Endpoint);
		}
	}
}

void ALastNeonGameMode::FillPlayerState(AController* NewPlayer, ALastNeonCharacter* Character)
{
	if (!NewPlayer || !Character)
	{
		return;
	}

	ALastNeonPlayerState* LastNeonState = Cast<ALastNeonPlayerState>(NewPlayer->PlayerState);
	if (!LastNeonState)
	{
		return;
	}

	// Region bieżący: po travelu decyduje opcja URL (?Region=...),
	// przy pierwszym wejściu — region startowy konta.
	ELastNeonRegion TravelRegion;
	const bool bHasTravelRegion = ALastNeonGameSession::ParseRegionOption(OptionsString, TravelRegion);

	UPlayerAccountSubsystem* Accounts = GetGameInstance() ? GetGameInstance()->GetSubsystem<UPlayerAccountSubsystem>() : nullptr;
	if (Accounts && Accounts->IsLoggedIn())
	{
		const FPlayerAccount Account = Accounts->GetCurrentAccount();
		LastNeonState->SetAccountInfo(Account.Username, Account.bIsAdmin, bHasTravelRegion ? TravelRegion : Account.StartRegion);
	}
	else
	{
		// Gość/tryb offline: nazwa z sesji, region z travela albo domyślny (Bielsko-Biała).
		LastNeonState->SetAccountInfo(LastNeonState->GetPlayerName(), false, bHasTravelRegion ? TravelRegion : ELastNeonRegion::BielskoBiala);
	}

	// Los i poziom z komponentów (po wczytaniu zapisu w OnPostLogin).
	LastNeonState->UpdateFromComponents(Character);
}

AActor* ALastNeonGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	// Region startowy: konto lokalne (single-player / host listen),
	// a przy respawnie/travelu — region zapisany w PlayerState.
	ELastNeonRegion StartRegion = ELastNeonRegion::BielskoBiala;
	bool bHasStartRegion = false;

	UPlayerAccountSubsystem* Accounts = GetGameInstance() ? GetGameInstance()->GetSubsystem<UPlayerAccountSubsystem>() : nullptr;
	if (Accounts && Accounts->IsLoggedIn())
	{
		StartRegion = Accounts->GetCurrentAccount().StartRegion;
		bHasStartRegion = true;
	}
	else if (Player)
	{
		if (ALastNeonPlayerState* LastNeonState = Cast<ALastNeonPlayerState>(Player->PlayerState))
		{
			if (!LastNeonState->AccountName.IsEmpty())
			{
				StartRegion = LastNeonState->CurrentRegion;
				bHasStartRegion = true;
			}
		}
	}

	if (bHasStartRegion)
	{
		// PlayerStart z tagiem równym nazwie regionu, np. "BielskoBiala".
		const FName RegionTag = GetLastNeonRegionTagName(StartRegion);
		TArray<AActor*> PlayerStarts;
		UGameplayStatics::GetAllActorsOfClass(GetWorld(), APlayerStart::StaticClass(), PlayerStarts);

		TArray<AActor*> MatchingStarts;
		for (AActor* Start : PlayerStarts)
		{
			if (Start && Start->ActorHasTag(RegionTag))
			{
				MatchingStarts.Add(Start);
			}
		}
		if (!MatchingStarts.IsEmpty())
		{
			// Kilka startów regionu (multiplayer): losowy, żeby gracze się nie nakładali.
			return MatchingStarts[FMath::RandRange(0, MatchingStarts.Num() - 1)];
		}
		UE_LOG(LogTemp, Warning, TEXT("LastNeon: brak PlayerStart z tagiem %s — mapa wymaga PlayerStart per region (patrz Content/Maps/README.md)."), *RegionTag.ToString());
	}

	return Super::ChoosePlayerStart_Implementation(Player);
}

void ALastNeonGameMode::OnPostLogin(AController* NewPlayer)
{
	Super::OnPostLogin(NewPlayer);

	APawn* Pawn = NewPlayer ? NewPlayer->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}

	UPlayerAccountSubsystem* Accounts = GetGameInstance() ? GetGameInstance()->GetSubsystem<UPlayerAccountSubsystem>() : nullptr;
	ALastNeonCharacter* Character = Cast<ALastNeonCharacter>(Pawn);
	if (!Character)
	{
		return;
	}

	if (Accounts && Accounts->IsLoggedIn())
	{
		const FPlayerAccount Account = Accounts->GetCurrentAccount();

		if (Account.bIsAdmin)
		{
			// Wersja administracyjna Marcusa: hybryda Runomanta-Łowca od 0 lvl + Echo.
			Character->ProgressionComponent->SetupAsAdminMarcus();

			FActorSpawnParameters SpawnParams;
			SpawnParams.Owner = Character;
			if (AEchoCompanionActor* Echo = GetWorld()->SpawnActor<AEchoCompanionActor>(
					EchoCompanionClass, Character->GetActorLocation() + FVector(120.0f, 120.0f, 40.0f), FRotator::ZeroRotator, SpawnParams))
			{
				Echo->SetFollowTarget(Character);
			}
		}
		else
		{
			Character->ProgressionComponent->PrimaryClass = Account.PrimaryClass;
		}

		// Pogoda liczona dla regionu startowego gracza.
		if (UWeatherSubsystem* Weather = GetWorld()->GetSubsystem<UWeatherSubsystem>())
		{
			Weather->PlayerRegion = Account.StartRegion;
		}

		// Mapa świata: region gracza od razu (bez czekania na tracker co 2 s) —
		// generator świata streamuje regiony wokół tego regionu.
		if (UWorldMapSubsystem* WorldMap = GetWorld()->GetSubsystem<UWorldMapSubsystem>())
		{
			WorldMap->SetCurrentPlayerRegion(Account.StartRegion);
		}

		LoadPlayerProgress(Character);
	}

	// Multiplayer: PlayerState widoczny dla wszystkich (konto, admin, region, los, poziom).
	FillPlayerState(NewPlayer, Character);

	// Zadania startowe: wspólne + zadanie losu od NEON-a.
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UNeonWorldSubsystem* Neon = GI->GetSubsystem<UNeonWorldSubsystem>())
		{
			const float Morality = Character->FateComponent->MoralityScore;
			Neon->OnNeonMessage.Broadcast(TEXT("NEON"), TEXT("Witaj w Meta Universum. Twój los zależy od twoich czynów."));
			(void)Neon->GetFateQuestForPlayer(Morality);
		}
	}
}

void ALastNeonGameMode::Logout(AController* Exiting)
{
	if (Exiting && Exiting->GetPawn())
	{
		SavePlayerProgress(Exiting->GetPawn());
	}
	Super::Logout(Exiting);
}

void ALastNeonGameMode::SavePlayerProgress(APawn* PlayerPawn)
{
	ALastNeonCharacter* Character = Cast<ALastNeonCharacter>(PlayerPawn);
	UPlayerAccountSubsystem* Accounts = GetGameInstance() ? GetGameInstance()->GetSubsystem<UPlayerAccountSubsystem>() : nullptr;
	if (!Character || !Accounts || !Accounts->IsLoggedIn())
	{
		return;
	}

	ULastNeonSaveGame* Save = Cast<ULastNeonSaveGame>(UGameplayStatics::CreateSaveGameObject(ULastNeonSaveGame::StaticClass()));
	Save->Level = Character->ProgressionComponent->Level;
	Save->XP = Character->ProgressionComponent->XP;
	Save->SkillPoints = Character->ProgressionComponent->SkillPoints;
	Save->IntellectPoints = Character->ProgressionComponent->IntellectPoints;
	Save->SkillPointsSpent = Character->ProgressionComponent->GetTotalSkillPointsSpent();
	Save->IntellectPointsSpent = Character->ProgressionComponent->GetTotalIntellectPointsSpent();
	Save->PrimaryClass = Character->ProgressionComponent->PrimaryClass;
	Save->SecondaryClass = Character->ProgressionComponent->SecondaryClass;
	Save->MoralityScore = Character->FateComponent->MoralityScore;
	Save->Resources = Character->InventoryComponent->Resources;
	Save->QuestProgress = Character->QuestComponent->GetSaveProgress();
	Save->Quests = Character->QuestComponent->GetTrackerStates();
	Save->Artifacts = Character->CraftingComponent->GetOwnedArtifacts();
	Save->PlayerLocation = Character->GetActorLocation();

	// Etap 7: pamięć NPC o czynach gracza zapisuje się razem z postępem konta.
	if (UReputationSubsystem* Reputation = GetGameInstance()->GetSubsystem<UReputationSubsystem>())
	{
		Save->NPCStates = Reputation->CollectNPCSaveStates();
	}

	ULastNeonSaveGame::SaveProgressForUser(Accounts->GetCurrentAccount().Username, Save);
}

void ALastNeonGameMode::LoadPlayerProgress(APawn* PlayerPawn)
{
	ALastNeonCharacter* Character = Cast<ALastNeonCharacter>(PlayerPawn);
	UPlayerAccountSubsystem* Accounts = GetGameInstance() ? GetGameInstance()->GetSubsystem<UPlayerAccountSubsystem>() : nullptr;
	if (!Character || !Accounts || !Accounts->IsLoggedIn())
	{
		return;
	}

	ULastNeonSaveGame* Save = ULastNeonSaveGame::LoadProgressForUser(Accounts->GetCurrentAccount().Username);
	if (!Save)
	{
		return;
	}

	Character->ProgressionComponent->Level = Save->Level;
	Character->ProgressionComponent->XP = Save->XP;
	Character->ProgressionComponent->SkillPoints = Save->SkillPoints;
	Character->ProgressionComponent->IntellectPoints = Save->IntellectPoints;
	Character->ProgressionComponent->RestoreSpentPoints(Save->SkillPointsSpent, Save->IntellectPointsSpent);
	Character->ProgressionComponent->PrimaryClass = Save->PrimaryClass;
	Character->ProgressionComponent->SecondaryClass = Save->SecondaryClass;
	Character->FateComponent->MoralityScore = Save->MoralityScore;
	Character->InventoryComponent->Resources = Save->Resources;
	// Multiplayer: mapa zasobów wczytana z zapisu musi trafić do lustrzanej tablicy replikacji.
	Character->InventoryComponent->RefreshReplication();
	Character->QuestComponent->RestoreProgress(Save->QuestProgress);
	Character->CraftingComponent->RestoreArtifacts(Save->Artifacts);
	Character->SetActorLocation(Save->PlayerLocation);

	// Etap 7: NPC odzyskują pamięć czynów (obecni w świecie od razu,
	// spawnowani później — w BeginPlay przez stany oczekujące).
	if (UReputationSubsystem* Reputation = GetGameInstance()->GetSubsystem<UReputationSubsystem>())
	{
		Reputation->SetPendingNPCSaveStates(Save->NPCStates);
	}
}
