#include "UI/SplashWidget.h"
#include "Components/TextBlock.h"
#include "TimerManager.h"

void USplashWidget::NativeConstruct()
{
	Super::NativeConstruct();
	bFinished = false;

	if (StudioText) StudioText->SetText(FText::FromString(TEXT("AMAZING LEGACY")));
	if (SubtitleText) SubtitleText->SetText(FText::FromString(TEXT("Stworzone przez człowieka i AI")));
	if (BetaText) BetaText->SetText(FText::FromString(TEXT("WERSJA BETA")));

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(SplashTimer, this, &USplashWidget::FinishSplash, SplashDuration, false);
	}
}

void USplashWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SplashTimer);
	}
	Super::NativeDestruct();
}

FReply USplashWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	SkipSplash();
	return FReply::Handled();
}

void USplashWidget::SkipSplash()
{
	FinishSplash();
}

void USplashWidget::FinishSplash()
{
	if (bFinished)
	{
		return;
	}
	bFinished = true;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SplashTimer);
	}
	OnSplashFinished.Broadcast();
}
