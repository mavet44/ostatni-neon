#include "UI/SettingsWidget.h"
#include "Components/Slider.h"
#include "Components/CheckBox.h"
#include "Components/ComboBoxString.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"

static const FString SettingsSlotName = TEXT("LastNeonSettings");

// Presety koloru neonu (kolejność zgodna z NeonColorCombo).
static const FLinearColor NeonColorPresets[] = {
	FLinearColor(0.0f, 0.9f, 0.85f, 1.0f),	// turkus neonowy
	FLinearColor(0.6f, 0.2f, 1.0f, 1.0f),	// fiolet
	FLinearColor(1.0f, 0.2f, 0.6f, 1.0f),	// róż
	FLinearColor(0.2f, 1.0f, 0.3f, 1.0f),	// zieleń
	FLinearColor(0.2f, 0.5f, 1.0f, 1.0f)	// błękit
};

void USettingsWidget::NativeConstruct()
{
	Super::NativeConstruct();

	FillCombos();

	if (ApplyButton) ApplyButton->OnClicked.AddDynamic(this, &USettingsWidget::HandleApplyClicked);
	if (BackButton) BackButton->OnClicked.AddDynamic(this, &USettingsWidget::HandleBackClicked);
	if (MouseSensitivitySlider)
	{
		MouseSensitivitySlider->OnValueChanged.AddDynamic(this, &USettingsWidget::HandleSensitivityChanged);
	}

	LoadSettings();
}

void USettingsWidget::FillCombos()
{
	if (GraphicsQualityCombo)
	{
		GraphicsQualityCombo->ClearOptions();
		GraphicsQualityCombo->AddOption(TEXT("Niska"));
		GraphicsQualityCombo->AddOption(TEXT("Średnia"));
		GraphicsQualityCombo->AddOption(TEXT("Wysoka"));
		GraphicsQualityCombo->AddOption(TEXT("Ultra"));
	}
	if (LanguageCombo)
	{
		LanguageCombo->ClearOptions();
		LanguageCombo->AddOption(TEXT("Polski"));
		LanguageCombo->AddOption(TEXT("English"));
	}
	if (NeonColorCombo)
	{
		NeonColorCombo->ClearOptions();
		NeonColorCombo->AddOption(TEXT("Turkus neonowy"));
		NeonColorCombo->AddOption(TEXT("Fiolet"));
		NeonColorCombo->AddOption(TEXT("Róż"));
		NeonColorCombo->AddOption(TEXT("Zieleń"));
		NeonColorCombo->AddOption(TEXT("Błękit"));
	}
}

FLastNeonSettings USettingsWidget::GetSavedSettings()
{
	if (UGameplayStatics::DoesSaveGameExist(SettingsSlotName, 0))
	{
		if (ULastNeonSettingsSave* Save = Cast<ULastNeonSettingsSave>(UGameplayStatics::LoadGameFromSlot(SettingsSlotName, 0)))
		{
			return Save->Settings;
		}
	}
	return FLastNeonSettings();
}

void USettingsWidget::LoadSettings()
{
	CurrentSettings = GetSavedSettings();
	RefreshControlsFromSettings();
}

void USettingsWidget::SaveSettings()
{
	ULastNeonSettingsSave* Save = Cast<ULastNeonSettingsSave>(
		UGameplayStatics::CreateSaveGameObject(ULastNeonSettingsSave::StaticClass()));
	if (!Save)
	{
		return;
	}
	Save->Settings = CurrentSettings;
	UGameplayStatics::SaveGameToSlot(Save, SettingsSlotName, 0);
}

void USettingsWidget::RefreshControlsFromSettings()
{
	if (MouseSensitivitySlider) MouseSensitivitySlider->SetValue(FMath::Clamp(CurrentSettings.MouseSensitivity / 2.0f, 0.0f, 1.0f));
	if (SprintSensitivitySlider) SprintSensitivitySlider->SetValue(FMath::Clamp(CurrentSettings.SprintSensitivity / 100.0f, 0.0f, 1.0f));
	if (CameraAutoFollowCheck) CameraAutoFollowCheck->SetIsChecked(CurrentSettings.bCameraAutoFollowMelee);
	if (QuickMeleeCheck) QuickMeleeCheck->SetIsChecked(CurrentSettings.bQuickMelee);
	if (AutoVaultCheck) AutoVaultCheck->SetIsChecked(CurrentSettings.bAutoVault);
	if (AutoFlashlightCheck) AutoFlashlightCheck->SetIsChecked(CurrentSettings.bAutoFlashlight);
	if (GraphicsQualityCombo) GraphicsQualityCombo->SetSelectedIndex(FMath::Clamp(CurrentSettings.GraphicsQuality, 0, 3));
	if (Limit30FPSCheck) Limit30FPSCheck->SetIsChecked(CurrentSettings.bLimit30FPS);
	if (MasterVolumeSlider) MasterVolumeSlider->SetValue(FMath::Clamp(CurrentSettings.MasterVolume, 0.0f, 1.0f));
	if (MusicVolumeSlider) MusicVolumeSlider->SetValue(FMath::Clamp(CurrentSettings.MusicVolume, 0.0f, 1.0f));
	if (ShowQuestTrackerCheck) ShowQuestTrackerCheck->SetIsChecked(CurrentSettings.bShowQuestTracker);
	if (HUDOpacitySlider) HUDOpacitySlider->SetValue(FMath::Clamp(CurrentSettings.HUDOpacity, 0.0f, 1.0f));
	if (LanguageCombo) LanguageCombo->SetSelectedIndex(CurrentSettings.Language == TEXT("en") ? 1 : 0);

	if (NeonColorCombo)
	{
		int32 BestIndex = 0;
		float BestDistance = FLT_MAX;
		for (int32 i = 0; i < UE_ARRAY_COUNT(NeonColorPresets); ++i)
		{
			const float Distance = (NeonColorPresets[i] - CurrentSettings.NeonColor).SizeSquared();
			if (Distance < BestDistance)
			{
				BestDistance = Distance;
				BestIndex = i;
			}
		}
		NeonColorCombo->SetSelectedIndex(BestIndex);
	}

	UpdateSensitivityLabel();
}

void USettingsWidget::ReadControlsIntoSettings()
{
	if (MouseSensitivitySlider) CurrentSettings.MouseSensitivity = FMath::Clamp(MouseSensitivitySlider->GetValue() * 2.0f, 0.1f, 2.0f);
	if (SprintSensitivitySlider) CurrentSettings.SprintSensitivity = FMath::Clamp(SprintSensitivitySlider->GetValue() * 100.0f, 0.0f, 100.0f);
	if (CameraAutoFollowCheck) CurrentSettings.bCameraAutoFollowMelee = CameraAutoFollowCheck->IsChecked();
	if (QuickMeleeCheck) CurrentSettings.bQuickMelee = QuickMeleeCheck->IsChecked();
	if (AutoVaultCheck) CurrentSettings.bAutoVault = AutoVaultCheck->IsChecked();
	if (AutoFlashlightCheck) CurrentSettings.bAutoFlashlight = AutoFlashlightCheck->IsChecked();
	if (GraphicsQualityCombo) CurrentSettings.GraphicsQuality = FMath::Clamp(GraphicsQualityCombo->GetSelectedIndex(), 0, 3);
	if (Limit30FPSCheck) CurrentSettings.bLimit30FPS = Limit30FPSCheck->IsChecked();
	if (MasterVolumeSlider) CurrentSettings.MasterVolume = FMath::Clamp(MasterVolumeSlider->GetValue(), 0.0f, 1.0f);
	if (MusicVolumeSlider) CurrentSettings.MusicVolume = FMath::Clamp(MusicVolumeSlider->GetValue(), 0.0f, 1.0f);
	if (ShowQuestTrackerCheck) CurrentSettings.bShowQuestTracker = ShowQuestTrackerCheck->IsChecked();
	if (HUDOpacitySlider) CurrentSettings.HUDOpacity = FMath::Clamp(HUDOpacitySlider->GetValue(), 0.1f, 1.0f);
	if (LanguageCombo) CurrentSettings.Language = LanguageCombo->GetSelectedIndex() == 1 ? TEXT("en") : TEXT("pl");
	if (NeonColorCombo)
	{
		const int32 Index = NeonColorCombo->GetSelectedIndex();
		if (Index >= 0 && Index < UE_ARRAY_COUNT(NeonColorPresets))
		{
			CurrentSettings.NeonColor = NeonColorPresets[Index];
		}
	}
}

void USettingsWidget::ApplyEngineSettings(const FLastNeonSettings& Settings)
{
	IConsoleManager& ConsoleManager = IConsoleManager::Get();

	// Limit FPS: cel bety to stabilne 30 FPS.
	if (IConsoleVariable* MaxFPS = ConsoleManager.FindConsoleVariable(TEXT("t.MaxFPS")))
	{
		MaxFPS->Set(Settings.bLimit30FPS ? 30 : 0, ECVF_SetByGameSetting);
	}

	// Jakość grafiki przez grupy skalowalności silnika (sg.*).
	const int32 Quality = FMath::Clamp(Settings.GraphicsQuality, 0, 3);
	const int32 ResolutionQuality = Quality == 0 ? 50 : (Quality == 1 ? 75 : 100);
	auto SetCVarInt = [&ConsoleManager](const TCHAR* Name, int32 Value)
	{
		if (IConsoleVariable* CVar = ConsoleManager.FindConsoleVariable(Name))
		{
			CVar->Set(Value, ECVF_SetByGameSetting);
		}
	};
	SetCVarInt(TEXT("sg.ResolutionQuality"), ResolutionQuality);
	SetCVarInt(TEXT("sg.ViewDistanceQuality"), Quality);
	SetCVarInt(TEXT("sg.AntiAliasingQuality"), Quality);
	SetCVarInt(TEXT("sg.ShadowQuality"), Quality);
	SetCVarInt(TEXT("sg.PostProcessQuality"), Quality);
	SetCVarInt(TEXT("sg.TextureQuality"), Quality);
	SetCVarInt(TEXT("sg.EffectsQuality"), Quality);
	SetCVarInt(TEXT("sg.FoliageQuality"), Quality);
	SetCVarInt(TEXT("sg.ShadingQuality"), Quality);
}

void USettingsWidget::ApplySettings()
{
	ReadControlsIntoSettings();
	ApplyEngineSettings(CurrentSettings);
	// Głośność, czułość i HUD: kod gry czyta je przez GetSavedSettings()
	// (mikser dźwięku bety podepnie się pod SoundMix w Blueprintach).
	SaveSettings();
	OnSettingsApplied.Broadcast(CurrentSettings);
}

void USettingsWidget::UpdateSensitivityLabel()
{
	if (SensitivityValueText)
	{
		const float Sensitivity = MouseSensitivitySlider
			? MouseSensitivitySlider->GetValue() * 2.0f
			: CurrentSettings.MouseSensitivity;
		SensitivityValueText->SetText(FText::FromString(FString::Printf(TEXT("%.2f"), Sensitivity)));
	}
}

void USettingsWidget::HandleSensitivityChanged(float Value)
{
	UpdateSensitivityLabel();
}

void USettingsWidget::HandleApplyClicked()
{
	ApplySettings();
}

void USettingsWidget::HandleBackClicked()
{
	OnSettingsClosed.Broadcast();
}
