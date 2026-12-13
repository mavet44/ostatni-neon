#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "METASeed/MetaSeedTypes.h"
#include "MetaSeedAdminWidget.generated.h"

class UTextBlock;
class UMetaSeedSubsystem;

/**
 * Panel METASeed dla admina Marcusa.
 *
 * Wizualizuje cykl poznawczy NEON-a warstwa po warstwie:
 * percepcja -> pamięć -> model świata -> rozumowanie -> planowanie
 * -> refleksja (SCI) -> uczenie. Blueprint WBP_MetaSeedAdmin wiąże
 * teksty; bez Blueprintu widget rysuje uproszczony pasek warstw.
 */
UCLASS()
class LASTNEON_API UMetaSeedAdminWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;

	UFUNCTION(BlueprintCallable, Category = "METASeed|Admin")
	void RefreshFromMetaSeed(UMetaSeedSubsystem* MetaSeed);

	/** Uruchamia pełny cykl poznawczy NEON-a (przycisk admina). */
	UFUNCTION(BlueprintCallable, Category = "METASeed|Admin")
	void RunCycle(UMetaSeedSubsystem* MetaSeed, int32 Generations = 5);

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> CycleText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> PlanText;

private:
	FMetaSeedCycleReport CachedReport;
	bool bHasReport = false;
};
