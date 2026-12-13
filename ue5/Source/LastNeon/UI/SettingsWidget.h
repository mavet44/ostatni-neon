#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/LastNeonSettings.h"
#include "SettingsWidget.generated.h"

class USlider;
class UCheckBox;
class UComboBoxString;
class UButton;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSettingsApplied, FLastNeonSettings, Settings);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSettingsClosed);

/**
 * Ekran ustawień Last Neon: kategorie jak w becie webowej
 * (Podstawowe, Grafika, Układ HUD, Czułość, Dźwięk, Personalizacja).
 * Zastosowanie: limit FPS i jakość grafiki przez CVary silnika;
 * pozostałe wartości gra czyta przez GetSavedSettings().
 */
UCLASS()
class LASTNEON_API USettingsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;

	UPROPERTY(BlueprintAssignable, Category = "Settings")
	FOnSettingsApplied OnSettingsApplied;

	UPROPERTY(BlueprintAssignable, Category = "Settings")
	FOnSettingsClosed OnSettingsClosed;

	/** Wczytuje ustawienia z zapisu i odświeża kontrolki. */
	UFUNCTION(BlueprintCallable, Category = "Settings")
	void LoadSettings();

	/** Zapisuje bieżące ustawienia do slotu. */
	UFUNCTION(BlueprintCallable, Category = "Settings")
	void SaveSettings();

	/** Odczytuje kontrolki, stosuje do silnika i zapisuje. */
	UFUNCTION(BlueprintCallable, Category = "Settings")
	void ApplySettings();

	UFUNCTION(BlueprintPure, Category = "Settings")
	FLastNeonSettings GetCurrentSettings() const { return CurrentSettings; }

	/** Ustawienia z zapisu (dla kodu gry: HUD, sterowanie, dźwięk). */
	UFUNCTION(BlueprintPure, Category = "Settings")
	static FLastNeonSettings GetSavedSettings();

	/** Stosuje limit FPS i jakość grafiki do silnika (CVary). */
	UFUNCTION(BlueprintCallable, Category = "Settings")
	static void ApplyEngineSettings(const FLastNeonSettings& Settings);

protected:
	// --- Czułość ---
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<USlider> MouseSensitivitySlider;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<USlider> SprintSensitivitySlider;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SensitivityValueText;

	// --- Podstawowe ---
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCheckBox> CameraAutoFollowCheck;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCheckBox> QuickMeleeCheck;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCheckBox> AutoVaultCheck;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCheckBox> AutoFlashlightCheck;

	// --- Grafika ---
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UComboBoxString> GraphicsQualityCombo;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCheckBox> Limit30FPSCheck;

	// --- Dźwięk ---
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<USlider> MasterVolumeSlider;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<USlider> MusicVolumeSlider;

	// --- HUD i personalizacja ---
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCheckBox> ShowQuestTrackerCheck;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<USlider> HUDOpacitySlider;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UComboBoxString> LanguageCombo;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UComboBoxString> NeonColorCombo;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> ApplyButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> BackButton;

	UFUNCTION()
	void HandleApplyClicked();

	UFUNCTION()
	void HandleBackClicked();

	UFUNCTION()
	void HandleSensitivityChanged(float Value);

private:
	void FillCombos();
	void RefreshControlsFromSettings();
	void ReadControlsIntoSettings();
	void UpdateSensitivityLabel();

	UPROPERTY(SaveGame, Category = "Settings")
	FLastNeonSettings CurrentSettings;
};
