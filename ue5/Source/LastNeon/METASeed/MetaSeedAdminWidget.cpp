#include "METASeed/MetaSeedAdminWidget.h"
#include "METASeed/MetaSeedSubsystem.h"
#include "METASeed/MetaSeedCoreSubsystem.h"
#include "Components/TextBlock.h"
#include "Rendering/DrawElements.h"

void UMetaSeedAdminWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (TitleText)
	{
		TitleText->SetText(FText::FromString(TEXT("METASeed — cyfrowy mózg NEON-a")));
	}
}

void UMetaSeedAdminWidget::RefreshFromMetaSeed(UMetaSeedSubsystem* MetaSeed)
{
	if (!MetaSeed)
	{
		return;
	}
	CachedReport = MetaSeed->LastCycleReport;
	bHasReport = CachedReport.bAvailable;
	if (CycleText)
	{
		CycleText->SetText(FText::FromString(MetaSeed->GetAdminCycleText()));
	}
	if (PlanText)
	{
		FString PlanLine = FString::Printf(TEXT("Plan pokolenia %d: wariant %s, cele: %s"),
			CachedReport.Plan.Generation,
			*CachedReport.Plan.EvolutionVariant,
			*FString::Join(CachedReport.Plan.Goals, TEXT(", ")));
		PlanText->SetText(FText::FromString(PlanLine));
	}
}

void UMetaSeedAdminWidget::RunCycle(UMetaSeedSubsystem* MetaSeed, int32 Generations)
{
	if (MetaSeed)
	{
		MetaSeed->RunCognitiveCycle(Generations);
	}
}

void UMetaSeedAdminWidget::RefreshSeeds(UMetaSeedCoreSubsystem* Seeds)
{
	if (!Seeds)
	{
		return;
	}
	Seeds->RequestSeeds();
	if (SeedsText)
	{
		SeedsText->SetText(FText::FromString(Seeds->GetAdminSeedsText()));
	}
}

void UMetaSeedAdminWidget::EvolveSeeds(UMetaSeedCoreSubsystem* Seeds)
{
	if (!Seeds)
	{
		return;
	}
	Seeds->EvolveSeeds(true, 6);
	if (SeedsText)
	{
		SeedsText->SetText(FText::FromString(Seeds->GetAdminSeedsText()));
	}
}

void UMetaSeedAdminWidget::RollbackSeed(UMetaSeedCoreSubsystem* Seeds)
{
	if (!Seeds)
	{
		return;
	}
	Seeds->RollbackSeed(-1);
	if (SeedsText)
	{
		SeedsText->SetText(FText::FromString(Seeds->GetAdminSeedsText()));
	}
}

void UMetaSeedAdminWidget::ToggleFreezeSeed(UMetaSeedCoreSubsystem* Seeds)
{
	if (!Seeds)
	{
		return;
	}
	Seeds->FreezeSeed(!Seeds->SeedState.bFrozen);
	if (SeedsText)
	{
		SeedsText->SetText(FText::FromString(Seeds->GetAdminSeedsText()));
	}
}

int32 UMetaSeedAdminWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 MaxLayer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	if (!bHasReport)
	{
		return MaxLayer;
	}
	// Pasek warstw cyklu poznawczego: 7 segmentów, jasność wg aktywności warstwy.
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const float BarHeight = 10.0f;
	const float SegmentWidth = Size.X / 7.0f;
	const float Activity[7] = {
		CachedReport.FreshObservations > 0 ? 1.0f : 0.3f,          // percepcja
		CachedReport.EpisodicMemoryTotal > 0 ? 1.0f : 0.3f,        // pamięć
		0.8f,                                                       // uczenie
		CachedReport.Conclusions.Num() > 0 ? 1.0f : 0.3f,          // rozumowanie
		CachedReport.Plan.bAvailable ? 1.0f : 0.3f,                // planowanie
		0.9f,                                                       // model świata
		CachedReport.VerifiedClaims + CachedReport.CorrectedClaims > 0 ? 1.0f : 0.4f // refleksja
	};
	for (int32 Index = 0; Index < 7; ++Index)
	{
		const FLinearColor Color(0.1f, 0.85f * Activity[Index], 0.9f * Activity[Index], 0.9f);
		FSlateDrawElement::MakeBox(
			OutDrawElements,
			MaxLayer + 1,
			AllottedGeometry.ToPaintGeometry(
				FVector2D(SegmentWidth - 4.0f, BarHeight),
				FSlateLayoutTransform(FVector2D(Index * SegmentWidth + 2.0f, Size.Y - BarHeight - 4.0f))),
			FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")),
			ESlateDrawEffect::None,
			Color);
	}
	return MaxLayer + 1;
}
