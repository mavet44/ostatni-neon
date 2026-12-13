#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TitleWidget.generated.h"

class UTextBlock;
class UProgressBar;
class UButton;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnTitleReady);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnTitleStartClicked);

/**
 * Ekran tytułowy LAST NEON: weryfikacja plików 0-100%,
 * po niej aktywny przycisk Start prowadzący do logowania.
 */
UCLASS()
class LASTNEON_API UTitleWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Weryfikacja plików zakończona — przycisk Start aktywny. */
	UPROPERTY(BlueprintAssignable, Category = "Menu")
	FOnTitleReady OnTitleReady;

	UPROPERTY(BlueprintAssignable, Category = "Menu")
	FOnTitleStartClicked OnStartClicked;

	/** Czas symulowanej weryfikacji plików (sekundy). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu")
	float VerificationDuration = 2.0f;

	UFUNCTION(BlueprintPure, Category = "Menu")
	float GetVerificationProgress() const { return VerificationProgress; }

	UFUNCTION(BlueprintPure, Category = "Menu")
	bool IsReady() const { return bReady; }

protected:
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> VerifyProgressBar;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> PercentText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> StartButton;

	UFUNCTION()
	void HandleStartClicked();

private:
	void UpdateVerificationUI();

	float VerificationProgress = 0.0f;
	bool bReady = false;
};
