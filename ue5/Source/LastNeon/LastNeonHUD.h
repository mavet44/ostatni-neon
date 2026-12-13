#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "LastNeonHUD.generated.h"

class UStatusBarWidget;
class UQuestTrackerWidget;
class UMinimapWidget;
class UHotbarWidget;
class USplashWidget;
class UTitleWidget;
class ULoginWidget;
class UQBRAINAdminTimelineWidget;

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

	/** Przepływ menu: Splash (Amazing Legacy) -> Tytuł (LAST NEON) -> Logowanie -> gra.
	 *  Klasy opcjonalne — bez nich HUD startuje od razu w grze (tryb deweloperski). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu")
	TSubclassOf<USplashWidget> SplashClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu")
	TSubclassOf<UTitleWidget> TitleClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu")
	TSubclassOf<ULoginWidget> LoginClass;

	/** Oś czasu Q-BRAIN 4D — tylko wersja administracyjna Marcusa. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Q-BRAIN 4D|Admin")
	TSubclassOf<UQBRAINAdminTimelineWidget> QBRAINAdminTimelineClass;

	UFUNCTION(BlueprintCallable, Category = "HUD")
	void RefreshHUD();

private:
	void ShowGameplayWidgets();
	void SetMenuInputMode(bool bMenuOpen);

	UFUNCTION()
	void HandleSplashFinished();

	UFUNCTION()
	void HandleTitleStartClicked();

	UFUNCTION()
	void HandleLoginSuccess();

	TObjectPtr<UStatusBarWidget> StatusBar;
	TObjectPtr<UQuestTrackerWidget> QuestTracker;
	TObjectPtr<UMinimapWidget> Minimap;
	TObjectPtr<UHotbarWidget> Hotbar;
	TObjectPtr<USplashWidget> Splash;
	TObjectPtr<UTitleWidget> Title;
	TObjectPtr<ULoginWidget> Login;
	TObjectPtr<UQBRAINAdminTimelineWidget> QBRAINAdminTimeline;
	bool bGameplayWidgetsShown = false;
	float RefreshTimer = 0.0f;
};
