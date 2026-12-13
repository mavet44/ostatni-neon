#include "LastNeonHUD.h"
#include "UI/StatusBarWidget.h"
#include "UI/QuestTrackerWidget.h"
#include "UI/MinimapWidget.h"
#include "UI/HotbarWidget.h"
#include "UI/SplashWidget.h"
#include "UI/TitleWidget.h"
#include "UI/LoginWidget.h"
#include "UI/SettingsWidget.h"
#include "QBRAIN/QBRAINAdminTimelineWidget.h"
#include "QBRAIN/QBRAINSubsystem.h"
#include "LastNeonCharacter.h"
#include "QuestComponent.h"
#include "NeonWorldSubsystem.h"
#include "PlayerAccountSubsystem.h"
#include "Blueprint/UserWidget.h"

void ALastNeonHUD::BeginPlay()
{
	Super::BeginPlay();

	// Zapisane ustawienia (FPS, jakość grafiki) stosowane od startu.
	USettingsWidget::ApplyEngineSettings(USettingsWidget::GetSavedSettings());

	APlayerController* PC = GetOwningPlayerController();
	if (!PC)
	{
		return;
	}

	// Przepływ menu: Splash -> Tytuł -> Logowanie -> gra.
	// Bez klas menu (tryb deweloperski) HUD gry pokazuje się od razu.
	if (SplashClass)
	{
		SetMenuInputMode(true);
		Splash = CreateWidget<USplashWidget>(PC, SplashClass);
		Splash->OnSplashFinished.AddDynamic(this, &ALastNeonHUD::HandleSplashFinished);
		Splash->AddToViewport(10);
		return;
	}
	ShowGameplayWidgets();
}

void ALastNeonHUD::SetMenuInputMode(bool bMenuOpen)
{
	APlayerController* PC = GetOwningPlayerController();
	if (!PC)
	{
		return;
	}
	if (bMenuOpen)
	{
		PC->SetInputMode(FInputModeUIOnly());
		PC->SetShowMouseCursor(true);
	}
	else
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
	}
}

void ALastNeonHUD::HandleSplashFinished()
{
	APlayerController* PC = GetOwningPlayerController();
	if (Splash)
	{
		Splash->RemoveFromParent();
		Splash = nullptr;
	}
	if (PC && TitleClass)
	{
		Title = CreateWidget<UTitleWidget>(PC, TitleClass);
		Title->OnStartClicked.AddDynamic(this, &ALastNeonHUD::HandleTitleStartClicked);
		Title->AddToViewport(10);
		return;
	}
	HandleTitleStartClicked();
}

void ALastNeonHUD::HandleTitleStartClicked()
{
	APlayerController* PC = GetOwningPlayerController();
	if (Title)
	{
		Title->RemoveFromParent();
		Title = nullptr;
	}

	// Zalogowany gracz (np. powrót z menu) pomija ekran logowania.
	UPlayerAccountSubsystem* Accounts = GetGameInstance() ? GetGameInstance()->GetSubsystem<UPlayerAccountSubsystem>() : nullptr;
	if (PC && LoginClass && !(Accounts && Accounts->IsLoggedIn()))
	{
		Login = CreateWidget<ULoginWidget>(PC, LoginClass);
		Login->OnLoginSuccess.AddDynamic(this, &ALastNeonHUD::HandleLoginSuccess);
		Login->AddToViewport(10);
		return;
	}
	HandleLoginSuccess();
}

void ALastNeonHUD::HandleLoginSuccess()
{
	if (Login)
	{
		Login->RemoveFromParent();
		Login = nullptr;
	}
	SetMenuInputMode(false);
	ShowGameplayWidgets();
}

void ALastNeonHUD::ShowGameplayWidgets()
{
	if (bGameplayWidgetsShown)
	{
		return;
	}
	bGameplayWidgetsShown = true;

	APlayerController* PC = GetOwningPlayerController();
	if (!PC)
	{
		return;
	}

	if (StatusBarClass)
	{
		StatusBar = CreateWidget<UStatusBarWidget>(PC, StatusBarClass);
		StatusBar->AddToViewport(1);
	}
	if (QuestTrackerClass)
	{
		QuestTracker = CreateWidget<UQuestTrackerWidget>(PC, QuestTrackerClass);
		QuestTracker->AddToViewport(1);
	}
	if (MinimapClass)
	{
		Minimap = CreateWidget<UMinimapWidget>(PC, MinimapClass);
		Minimap->AddToViewport(1);
	}
	if (HotbarClass)
	{
		Hotbar = CreateWidget<UHotbarWidget>(PC, HotbarClass);
		Hotbar->AddToViewport(1);
	}

	// Q-BRAIN 4D: oś czasu świata tylko dla admina Marcusa.
	UPlayerAccountSubsystem* Accounts = GetGameInstance() ? GetGameInstance()->GetSubsystem<UPlayerAccountSubsystem>() : nullptr;
	if (QBRAINAdminTimelineClass && Accounts && Accounts->IsAdmin())
	{
		QBRAINAdminTimeline = CreateWidget<UQBRAINAdminTimelineWidget>(PC, QBRAINAdminTimelineClass);
		QBRAINAdminTimeline->AddToViewport(2);
		if (UQBRAINSubsystem* QBRAIN = GetGameInstance()->GetSubsystem<UQBRAINSubsystem>())
		{
			QBRAIN->RequestTimeline();
			QBRAIN->RequestProjection();
			QBRAIN->RequestForecast();
			QBRAINAdminTimeline->RefreshFromQBRAIN(QBRAIN);
		}
	}

	RefreshHUD();
}

void ALastNeonHUD::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	RefreshTimer += DeltaSeconds;
	if (RefreshTimer >= 0.25f)
	{
		RefreshTimer = 0.0f;
		RefreshHUD();
	}
}

void ALastNeonHUD::RefreshHUD()
{
	APlayerController* PC = GetOwningPlayerController();
	ALastNeonCharacter* Character = PC ? Cast<ALastNeonCharacter>(PC->GetPawn()) : nullptr;
	if (!Character)
	{
		return;
	}

	if (StatusBar)
	{
		StatusBar->RefreshFromSurvival(Character->SurvivalComponent, Character->ProgressionComponent->Level, Character->FateComponent->MoralityScore);
	}
	if (Hotbar)
	{
		Hotbar->RefreshFromInventory(Character->InventoryComponent);
	}
	if (QuestTracker && Character->QuestComponent)
	{
		// Tracker pokazuje żywy postęp zadań z QuestComponent (cele z licznikami).
		QuestTracker->SetQuests(Character->QuestComponent->GetTrackerStates());
	}
	if (QBRAINAdminTimeline && GetGameInstance())
	{
		if (UQBRAINSubsystem* QBRAIN = GetGameInstance()->GetSubsystem<UQBRAINSubsystem>())
		{
			QBRAINAdminTimeline->RefreshFromQBRAIN(QBRAIN);
		}
	}
}
