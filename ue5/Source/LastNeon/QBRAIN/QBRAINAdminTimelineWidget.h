#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "QBRAIN/QBRAINTypes.h"
#include "QBRAINAdminTimelineWidget.generated.h"

class UTextBlock;
class UQBRAINSubsystem;

/**
 * Oś czasu Q-BRAIN 4D dla admina Marcusa.
 *
 * Wizualizuje świat jako przestrzeń 3D powiązaną ze zmienną czasu t:
 * przeszłe snapshoty i wydarzenia po lewej, bieżące t w centrum oraz
 * projekcje przyszłych pokoleń po prawej. Czas jest zmienną obliczeniową
 * modelu, nie dowodem dodatkowego wymiaru przestrzennego.
 *
 * Panel NEON-a i Dom NEON-a odwzorowują obraz Wiktora: świetlista
 * kula-mózg, dwa pierścienie A/B, strumienie wejścia/wyjścia, ciemne
 * tło obwodów oraz graf QPY do edycji dotykowej przez Marcusa. Dane
 * pochodzą z JSON visualization/spatial_interface.py rdzenia NEON-a.
 */
UCLASS()
class LASTNEON_API UQBRAINAdminTimelineWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;

	UFUNCTION(BlueprintCallable, Category = "Q-BRAIN 4D|Admin")
	void RefreshFromQBRAIN(UQBRAINSubsystem* QBRAIN);

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SummaryText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TimelineText;

private:
	TArray<FQBRAINAdminTimelinePoint> CachedPoints;
	int32 CurrentGeneration = 0;
};
