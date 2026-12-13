#include "LastNeonHUD.h"
#include "UI/StatusBarWidget.h"
#include "UI/QuestTrackerWidget.h"
#include "UI/MinimapWidget.h"
#include "UI/HotbarWidget.h"
#include "LastNeonCharacter.h"
#include "NeonWorldSubsystem.h"
#include "Blueprint/UserWidget.h"

void ALastNeonHUD::BeginPlay()
{
	Super::BeginPlay();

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

	// Zadania startowe z NEON-a: wspólne + los gracza.
	if (QuestTracker && GetGameInstance())
	{
		if (UNeonWorldSubsystem* Neon = GetGameInstance()->GetSubsystem<UNeonWorldSubsystem>())
		{
			TArray<FLastNeonQuestState> Quests = Neon->GetSharedQuests();
			if (ALastNeonCharacter* Character = Cast<ALastNeonCharacter>(PC->GetPawn()))
			{
				Quests.Add(Neon->GetFateQuestForPlayer(Character->FateComponent->MoralityScore));
			}
			QuestTracker->SetQuests(Quests);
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
}
