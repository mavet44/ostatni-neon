#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "LastNeonHUD.generated.h"

class UStatusBarWidget;
class UQuestTrackerWidget;
class UMinimapWidget;
class UHotbarWidget;

/**
 * HUD Last Neon w stylu mobilnych MMORPG: półprzezroczysty i czytelny,
 * środek ekranu wolny dla awatara i świata.
 * Klasy widgetów ustawiane w Blueprintach (WBP_*) opartych o klasy C++.
 */
UCLASS()
class LASTNEON_API ALastNeonHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	TSubclassOf<UStatusBarWidget> StatusBarClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	TSubclassOf<UQuestTrackerWidget> QuestTrackerClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	TSubclassOf<UMinimapWidget> MinimapClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	TSubclassOf<UHotbarWidget> HotbarClass;

	UFUNCTION(BlueprintCallable, Category = "HUD")
	void RefreshHUD();

private:
	TObjectPtr<UStatusBarWidget> StatusBar;
	TObjectPtr<UQuestTrackerWidget> QuestTracker;
	TObjectPtr<UMinimapWidget> Minimap;
	TObjectPtr<UHotbarWidget> Hotbar;
	float RefreshTimer = 0.0f;
};
