#include "LastNeonGameMode.h"
#include "LastNeonCharacter.h"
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
#include "WeatherSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"

ALastNeonGameMode::ALastNeonGameMode()
{
	DefaultPawnClass = ALastNeonCharacter::StaticClass();
	HUDClass = ALastNeonHUD::StaticClass();
	EchoCompanionClass = AEchoCompanionActor::StaticClass();
}

void ALastNeonGameMode::BeginPlay()
{
	Super::BeginPlay();

	// Stabilne 30 FPS.
	if (IConsoleVariable* MaxFPSCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS")))
	{
		MaxFPSCVar->Set(TargetFrameRate);
	}

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UNeonWorldSubsystem* Neon = GI->GetSubsystem<UNeonWorldSubsystem>())
		{
			Neon->StartWorldClock();
		}
	}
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

		LoadPlayerProgress(Character);
	}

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
	Character->QuestComponent->RestoreProgress(Save->QuestProgress);
	Character->CraftingComponent->RestoreArtifacts(Save->Artifacts);
	Character->SetActorLocation(Save->PlayerLocation);
}
