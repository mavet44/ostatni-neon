#include "UI/TitleWidget.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Components/Button.h"

void UTitleWidget::NativeConstruct()
{
	Super::NativeConstruct();
	VerificationProgress = 0.0f;
	bReady = false;

	if (TitleText) TitleText->SetText(FText::FromString(TEXT("LAST NEON")));
	if (StartButton)
	{
		StartButton->SetIsEnabled(false);
		StartButton->OnClicked.AddDynamic(this, &UTitleWidget::HandleStartClicked);
	}
	UpdateVerificationUI();
}

void UTitleWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (bReady)
	{
		return;
	}

	const float SafeDuration = FMath::Max(0.1f, VerificationDuration);
	VerificationProgress = FMath::Clamp(VerificationProgress + InDeltaTime / SafeDuration, 0.0f, 1.0f);
	UpdateVerificationUI();

	if (VerificationProgress >= 1.0f)
	{
		bReady = true;
		if (StartButton)
		{
			StartButton->SetIsEnabled(true);
		}
		if (PercentText)
		{
			PercentText->SetText(FText::FromString(TEXT("Weryfikacja zakończona. Witaj w Meta Universum.")));
		}
		OnTitleReady.Broadcast();
	}
}

void UTitleWidget::UpdateVerificationUI()
{
	if (VerifyProgressBar)
	{
		VerifyProgressBar->SetPercent(VerificationProgress);
	}
	if (PercentText && !bReady)
	{
		const int32 Percent = FMath::RoundToInt(VerificationProgress * 100.0f);
		PercentText->SetText(FText::FromString(FString::Printf(TEXT("Weryfikacja plików (%d%%)"), Percent)));
	}
}

void UTitleWidget::HandleStartClicked()
{
	if (bReady)
	{
		OnStartClicked.Broadcast();
	}
}
