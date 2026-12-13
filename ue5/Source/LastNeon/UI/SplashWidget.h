#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SplashWidget.generated.h"

class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSplashFinished);

/**
 * Ekran startowy studia Amazing Legacy (człowiek + AI).
 * Po 2,5 s przechodzi dalej; kliknięcie pomija od razu.
 */
UCLASS()
class LASTNEON_API USplashWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	UPROPERTY(BlueprintAssignable, Category = "Menu")
	FOnSplashFinished OnSplashFinished;

	/** Czas wyświetlania ekranu studia (sekundy). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu")
	float SplashDuration = 2.5f;

	UFUNCTION(BlueprintCallable, Category = "Menu")
	void SkipSplash();

protected:
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> StudioText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SubtitleText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> BetaText;

private:
	void FinishSplash();

	FTimerHandle SplashTimer;
	bool bFinished = false;
};
