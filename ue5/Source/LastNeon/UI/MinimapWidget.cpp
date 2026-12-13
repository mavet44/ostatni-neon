#include "UI/MinimapWidget.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Kismet/GameplayStatics.h"

int32 UMinimapWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const FVector2D Center = Size * 0.5f;
	const float Radius = FMath::Min(Size.X, Size.Y) * 0.48f;
	const FSlateBrush* Brush = FCoreStyle::Get().GetBrush("WhiteBrush");

	// Tło minimapy (półprzezroczyste, czytelne).
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId,
		AllottedGeometry.ToPaintGeometry(FVector2D(Radius * 2.0f, Radius * 2.0f), FSlateLayoutTransform(Center - FVector2D(Radius, Radius))),
		Brush, ESlateDrawEffect::None, FLinearColor(0.02f, 0.08f, 0.10f, 0.55f));

	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player)
	{
		return LayerId + 1;
	}

	const FVector PlayerLoc = Player->GetActorLocation();
	const float YawRad = FMath::DegreesToRadians(Player->GetControlRotation().Yaw);
	const float CosYaw = FMath::Cos(YawRad);
	const float SinYaw = FMath::Sin(YawRad);

	auto WorldToMap = [&](const FVector& WorldPos) -> FVector2D
	{
		const FVector Delta = WorldPos - PlayerLoc;
		const float MapX = (Delta.X * CosYaw + Delta.Y * SinYaw) / WorldRadius * Radius;
		const float MapY = (Delta.X * SinYaw - Delta.Y * CosYaw) / WorldRadius * Radius;
		return Center + FVector2D(MapX, MapY);
	};

	// Punkty lokacji.
	for (const FVector& POI : PointsOfInterest)
	{
		const FVector2D Pos = WorldToMap(POI);
		if (FVector2D::Distance(Pos, Center) <= Radius)
		{
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1,
				AllottedGeometry.ToPaintGeometry(FVector2D(6.0f, 6.0f), FSlateLayoutTransform(Pos - FVector2D(3.0f, 3.0f))),
				Brush, ESlateDrawEffect::None, FLinearColor(0.2f, 0.95f, 1.0f, 0.9f));
		}
	}

	// Gracz na środku + znacznik północy (kompas).
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 2,
		AllottedGeometry.ToPaintGeometry(FVector2D(8.0f, 8.0f), FSlateLayoutTransform(Center - FVector2D(4.0f, 4.0f))),
		Brush, ESlateDrawEffect::None, FLinearColor(1.0f, 0.85f, 0.2f, 1.0f));
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 2,
		AllottedGeometry.ToPaintGeometry(FVector2D(6.0f, 6.0f), FSlateLayoutTransform(Center + FVector2D(-3.0f, -Radius))),
		Brush, ESlateDrawEffect::None, FLinearColor(1.0f, 0.3f, 0.4f, 1.0f));

	return LayerId + 3;
}
