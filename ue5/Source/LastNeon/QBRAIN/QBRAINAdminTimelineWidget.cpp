#include "QBRAIN/QBRAINAdminTimelineWidget.h"
#include "QBRAIN/QBRAINSubsystem.h"
#include "Components/TextBlock.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

void UQBRAINAdminTimelineWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		RefreshFromQBRAIN(GameInstance->GetSubsystem<UQBRAINSubsystem>());
	}
}

void UQBRAINAdminTimelineWidget::RefreshFromQBRAIN(UQBRAINSubsystem* QBRAIN)
{
	if (!QBRAIN)
	{
		return;
	}
	CachedPoints = QBRAIN->AdminTimelinePoints;
	CurrentGeneration = 0;
	for (const FQBRAINAdminTimelinePoint& Point : CachedPoints)
	{
		if (!Point.Time.bProjection)
		{
			CurrentGeneration = FMath::Max(CurrentGeneration, Point.Time.Generation);
		}
	}
	if (TitleText)
	{
		TitleText->SetText(FText::FromString(TEXT("Q-BRAIN 4D — oś czasu świata")));
	}
	if (SummaryText)
	{
		SummaryText->SetText(FText::FromString(QBRAIN->LastDecisionReason.IsEmpty()
			? TEXT("Przestrzeń 3D + zmienna czasu t. Projekcja jest scenariuszem, nie gwarancją.")
			: QBRAIN->LastDecisionReason));
	}
	if (TimelineText)
	{
		TimelineText->SetText(FText::FromString(QBRAIN->GetAdminTimelineText()));
	}
	InvalidateLayoutAndVolatility();
}

int32 UQBRAINAdminTimelineWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const FSlateBrush* Brush = FCoreStyle::Get().GetBrush("WhiteBrush");
	if (!Brush || Size.X < 80.0f || Size.Y < 40.0f)
	{
		return LayerId + 1;
	}

	const float AxisY = Size.Y * 0.58f;
	const float Left = 18.0f;
	const float Right = Size.X - 18.0f;
	const float CenterX = Size.X * 0.5f;

	// Tło panelu admina: półprzezroczyste, czytelne na tle świata.
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId,
		AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(FVector2D::ZeroVector)),
		Brush, ESlateDrawEffect::None, FLinearColor(0.01f, 0.05f, 0.08f, 0.58f));

	// Oś czasu: przeszłość -> bieżące t -> projekcja.
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1,
		AllottedGeometry.ToPaintGeometry(FVector2D(Right - Left, 2.0f), FSlateLayoutTransform(FVector2D(Left, AxisY))),
		Brush, ESlateDrawEffect::None, FLinearColor(0.25f, 0.85f, 1.0f, 0.75f));

	// Znacznik bieżącego t.
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 2,
		AllottedGeometry.ToPaintGeometry(FVector2D(3.0f, 26.0f), FSlateLayoutTransform(FVector2D(CenterX - 1.5f, AxisY - 13.0f))),
		Brush, ESlateDrawEffect::None, FLinearColor(1.0f, 0.85f, 0.2f, 0.95f));

	int32 MinGeneration = CurrentGeneration;
	int32 MaxGeneration = CurrentGeneration;
	for (const FQBRAINAdminTimelinePoint& Point : CachedPoints)
	{
		MinGeneration = FMath::Min(MinGeneration, Point.Time.Generation);
		MaxGeneration = FMath::Max(MaxGeneration, Point.Time.Generation);
	}
	const int32 PastSpan = FMath::Max(1, CurrentGeneration - MinGeneration);
	const int32 FutureSpan = FMath::Max(1, MaxGeneration - CurrentGeneration);

	for (const FQBRAINAdminTimelinePoint& Point : CachedPoints)
	{
		float X = CenterX;
		if (Point.Time.Generation < CurrentGeneration)
		{
			X = CenterX - (static_cast<float>(CurrentGeneration - Point.Time.Generation) / PastSpan) * (CenterX - Left);
		}
		else if (Point.Time.Generation > CurrentGeneration)
		{
			X = CenterX + (static_cast<float>(Point.Time.Generation - CurrentGeneration) / FutureSpan) * (Right - CenterX);
		}
		const float PointSize = Point.bCompleteSnapshot ? 9.0f : 7.0f;
		FLinearColor Color = Point.Time.bProjection
			? FLinearColor(0.65f, 0.35f, 1.0f, 0.92f)
			: FLinearColor(0.2f, 0.95f, 1.0f, 0.92f);
		if (Point.Risk > 0.65f)
		{
			Color = FLinearColor(1.0f, 0.3f, 0.35f, 0.95f);
		}
		else if (Point.Risk > 0.4f)
		{
			Color = FLinearColor(1.0f, 0.65f, 0.2f, 0.95f);
		}
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 3,
			AllottedGeometry.ToPaintGeometry(FVector2D(PointSize, PointSize), FSlateLayoutTransform(FVector2D(X - PointSize * 0.5f, AxisY - PointSize * 0.5f))),
			Brush, ESlateDrawEffect::None, Color);

		if (Point.Time.bProjection && Point.Uncertainty > 0.0f)
		{
			const float UncertaintyWidth = FMath::Clamp(Point.Uncertainty * 42.0f, 4.0f, 42.0f);
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 2,
				AllottedGeometry.ToPaintGeometry(FVector2D(UncertaintyWidth, 2.0f), FSlateLayoutTransform(FVector2D(X - UncertaintyWidth * 0.5f, AxisY + 9.0f))),
				Brush, ESlateDrawEffect::None, FLinearColor(0.65f, 0.35f, 1.0f, 0.45f));
		}
	}
	return LayerId + 4;
}
