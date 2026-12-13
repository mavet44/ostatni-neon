#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MinimapWidget.generated.h"

/**
 * Okrągła minimapa z kompasem (prawy górny róg, jak w mobilnych MMORPG).
 * Rysowana proceduralnie w NativePaint: gracz na środku, punkty lokacji wokół.
 */
UCLASS()
class LASTNEON_API UMinimapWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minimap")
	float WorldRadius = 6000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minimap")
	TArray<FVector> PointsOfInterest;

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
};
