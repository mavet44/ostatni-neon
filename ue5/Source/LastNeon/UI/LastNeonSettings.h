#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "LastNeonSettings.generated.h"

/**
 * Ustawienia gry Last Neon (odpowiednik ustawień bety webowej):
 * podstawowe, grafika, układ HUD, czułość, dźwięk, personalizacja.
 */
USTRUCT(BlueprintType)
struct FLastNeonSettings
{
	GENERATED_BODY()

	// --- Czułość ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Settings")
	float MouseSensitivity = 1.0f;

	/** Czułość sprintu (próg wychylenia gałki / klawisza). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Settings")
	float SprintSensitivity = 60.0f;

	// --- Podstawowe (sterowanie) ---

	/** Kamera podąża za celem w walce wręcz. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Settings")
	bool bCameraAutoFollowMelee = true;

	/** Szybki atak wręcz jednym przyciskiem. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Settings")
	bool bQuickMelee = true;

	/** Automatyczne przeskakiwanie przeszkód. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Settings")
	bool bAutoVault = false;

	/** Latarka włącza się sama po zmroku. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Settings")
	bool bAutoFlashlight = true;

	// --- Grafika ---

	/** 0 = Niska, 1 = Średnia, 2 = Wysoka, 3 = Ultra. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Settings")
	int32 GraphicsQuality = 2;

	/** Limit 30 FPS (cel wydajności bety mobilnej). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Settings")
	bool bLimit30FPS = true;

	// --- Dźwięk ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Settings")
	float MasterVolume = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Settings")
	float MusicVolume = 0.6f;

	// --- Personalizacja i HUD ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Settings")
	FString Language = TEXT("pl");

	/** Kolor neonu gracza (personalizacja światła i UI). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Settings")
	FLinearColor NeonColor = FLinearColor(0.0f, 0.9f, 0.85f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Settings")
	bool bShowQuestTracker = true;

	/** Krycie HUD (interfejs półprzezroczysty, tekst czytelny). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Settings")
	float HUDOpacity = 0.85f;
};

/** Zapis ustawień gry (slot "LastNeonSettings"). */
UCLASS()
class LASTNEON_API ULastNeonSettingsSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Settings")
	FLastNeonSettings Settings;
};
