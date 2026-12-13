#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LoadingWidget.generated.h"

class UTextBlock;
class UProgressBar;
class UButton;

/**
 * Ekran ładowania: postęp w procentach i porady lore Meta Universum
 * (rotacja co 4 s, przyciski poprzednia/następna).
 */
UCLASS()
class LASTNEON_API ULoadingWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Ustawia postęp ładowania 0..1. */
	UFUNCTION(BlueprintCallable, Category = "Menu")
	void SetProgress(float Progress);

	UFUNCTION(BlueprintPure, Category = "Menu")
	float GetProgress() const { return CurrentProgress; }

	UFUNCTION(BlueprintCallable, Category = "Menu")
	void ShowNextTip();

	UFUNCTION(BlueprintCallable, Category = "Menu")
	void ShowPrevTip();

	/** Porady lore (PL) — edytowalne w Blueprintach. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu")
	TArray<FString> LoreTips;

	/** Co ile sekund zmienia się porada automatycznie. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu")
	float TipRotationInterval = 4.0f;

protected:
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> PercentText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> LoadingProgressBar;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TipText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> PrevTipButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> NextTipButton;

	UFUNCTION()
	void HandlePrevTipClicked();

	UFUNCTION()
	void HandleNextTipClicked();

private:
	void ShowTip(int32 Index);
	void BuildDefaultTips();

	float CurrentProgress = 0.0f;
	int32 CurrentTipIndex = 0;
	float TipTimer = 0.0f;
};
