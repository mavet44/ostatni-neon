#include "UI/StatusBarWidget.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "SurvivalComponent.h"

void UStatusBarWidget::NativeConstruct()
{
	Super::NativeConstruct();
}

void UStatusBarWidget::RefreshFromSurvival(USurvivalComponent* Survival, int32 Level, float MoralityScore)
{
	if (!Survival)
	{
		return;
	}
	if (HealthBar) HealthBar->SetPercent(Survival->GetHealthPercent());
	if (HungerBar) HungerBar->SetPercent(Survival->GetHungerPercent());
	if (EnergyBar) EnergyBar->SetPercent(Survival->GetEnergyPercent());
	if (ManaBar) ManaBar->SetPercent(Survival->GetManaPercent());
	if (LevelText) LevelText->SetText(FText::FromString(FString::Printf(TEXT("Poziom %d"), Level)));
	if (FateText)
	{
		const FString Fate = MoralityScore >= 30.0f ? TEXT("Los: niewinny i czysty")
			: (MoralityScore <= -30.0f ? TEXT("Los: winny i nieczysty") : TEXT("Los: neutralny"));
		FateText->SetText(FText::FromString(Fate));
	}
}
