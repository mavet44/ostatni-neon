#include "UI/LoadingWidget.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Components/Button.h"

void ULoadingWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (LoreTips.IsEmpty())
	{
		BuildDefaultTips();
	}

	if (PrevTipButton) PrevTipButton->OnClicked.AddDynamic(this, &ULoadingWidget::HandlePrevTipClicked);
	if (NextTipButton) NextTipButton->OnClicked.AddDynamic(this, &ULoadingWidget::HandleNextTipClicked);

	CurrentTipIndex = 0;
	TipTimer = 0.0f;
	ShowTip(CurrentTipIndex);
	SetProgress(CurrentProgress);
}

void ULoadingWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	TipTimer += InDeltaTime;
	if (TipTimer >= FMath::Max(0.5f, TipRotationInterval))
	{
		TipTimer = 0.0f;
		ShowNextTip();
	}
}

void ULoadingWidget::SetProgress(float Progress)
{
	CurrentProgress = FMath::Clamp(Progress, 0.0f, 1.0f);
	if (LoadingProgressBar)
	{
		LoadingProgressBar->SetPercent(CurrentProgress);
	}
	if (PercentText)
	{
		const int32 Percent = FMath::RoundToInt(CurrentProgress * 100.0f);
		PercentText->SetText(FText::FromString(FString::Printf(TEXT("Ładowanie... %d%%"), Percent)));
	}
}

void ULoadingWidget::ShowNextTip()
{
	if (LoreTips.IsEmpty())
	{
		return;
	}
	ShowTip((CurrentTipIndex + 1) % LoreTips.Num());
}

void ULoadingWidget::ShowPrevTip()
{
	if (LoreTips.IsEmpty())
	{
		return;
	}
	ShowTip((CurrentTipIndex - 1 + LoreTips.Num()) % LoreTips.Num());
}

void ULoadingWidget::ShowTip(int32 Index)
{
	if (!LoreTips.IsValidIndex(Index))
	{
		return;
	}
	CurrentTipIndex = Index;
	if (TipText)
	{
		TipText->SetText(FText::FromString(LoreTips[CurrentTipIndex]));
	}
}

void ULoadingWidget::HandlePrevTipClicked()
{
	TipTimer = 0.0f;
	ShowPrevTip();
}

void ULoadingWidget::HandleNextTipClicked()
{
	TipTimer = 0.0f;
	ShowNextTip();
}

void ULoadingWidget::BuildDefaultTips()
{
	LoreTips.Add(TEXT("NEON jest bogiem Meta Universum. Jego rdzeń działa osobno od gry i analizuje każdy twój czyn."));
	LoreTips.Add(TEXT("Neonowe wilki polują nocą. Ognisko i neonowa latarnia trzymają je z daleka."));
	LoreTips.Add(TEXT("Runy pulsują magią. Pył runiczny znajdziesz w ruinach — służy do tworzenia amuletów."));
	LoreTips.Add(TEXT("Dom NEON-a koło Bielska-Białej to bezpieczna przystań. NEON przyjmuje tam ofiary."));
	LoreTips.Add(TEXT("Twój los zależy od czynów: możesz być niewinny i czysty albo winny i nieczysty. Świat reaguje na obie ścieżki."));
	LoreTips.Add(TEXT("Czwarty wymiar Meta Universum to prawdziwy czas — dzień i noc w grze płyną razem z twoim zegarem."));
	LoreTips.Add(TEXT("Za niszczenie obiektów nie ma XP — tylko zasoby. XP zdobywasz za zadania i rozwój postaci."));
}
