#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Responsibility/ResponsibilityTypes.h"
#include "ResponsibilityWidget.generated.h"

class UTextBlock;
class UButton;
class UComboBoxString;
class UVerticalBox;
class UResponsibilitySubsystem;

/**
 * Panel admina Marcusa: księga Algorithmic Responsibility.
 *
 * Pokazuje listę decyzji NEON-a (id, typ, status, źródło), szczegóły
 * wybranej decyzji (przesłanki SCI i Q-BRAIN 4D, oczekiwane
 * i rzeczywiste skutki, błąd i korekta), sekcję audytu (trafność
 * projekcji, błędy wg klas, integralność łańcucha hashy) oraz
 * przycisk ewaluacji decyzji należnych. Panel działa tak samo
 * z rdzeniem NEON-a i w trybie offline (księga lokalna).
 *
 * Blueprint (WBP_Responsibility) powinien zawierać widgety o nazwach:
 * TitleText, StatusText, DecisionCombo, DecisionRowsBox (w ScrollBox),
 * DetailsText (w ScrollBox), AuditText, EvaluateButton,
 * RefreshButton, PrevButton, NextButton. Wszystkie są opcjonalne —
 * brakujący element po prostu się nie wyświetla.
 */
UCLASS()
class LASTNEON_API UResponsibilityWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	/** Odświeża panel z cache podsystemu odpowiedzialności. */
	UFUNCTION(BlueprintCallable, Category = "Responsibility|Admin")
	void RefreshPanel();

	/** Pobiera świeże dane księgi z rdzenia i odświeża panel. */
	UFUNCTION(BlueprintCallable, Category = "Responsibility|Admin")
	void RequestFreshData();

	/** Wybiera decyzję do szczegółów po identyfikatorze. */
	UFUNCTION(BlueprintCallable, Category = "Responsibility|Admin")
	void SelectDecisionById(const FString& DecisionId);

	/** Identyfikator aktualnie wybranej decyzji ("" = brak). */
	UFUNCTION(BlueprintPure, Category = "Responsibility|Admin")
	FString GetSelectedDecisionId() const;

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> StatusText;

	/** Lista wyboru decyzji (id • typ • status • źródło). */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UComboBoxString> DecisionCombo;

	/** Wiersze listy decyzji budowane dynamicznie (w ScrollBox). */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UVerticalBox> DecisionRowsBox;

	/** Szczegóły wybranej decyzji (w ScrollBox). */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> DetailsText;

	/** Sekcja audytu księgi. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> AuditText;

	/** Ewaluacja decyzji należnych (po horyzoncie). */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> EvaluateButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> RefreshButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> PrevButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> NextButton;

	UFUNCTION()
	void HandleEvaluateClicked();

	UFUNCTION()
	void HandleRefreshClicked();

	UFUNCTION()
	void HandlePrevClicked();

	UFUNCTION()
	void HandleNextClicked();

	UFUNCTION()
	void HandleDecisionSelectionChanged(FString SelectedItem, ESelectInfo::Type SelectionType);

	UFUNCTION()
	void HandleDecisionsUpdated();

	UFUNCTION()
	void HandleAuditUpdated(FResponsibilityAudit Audit);

	UFUNCTION()
	void HandleDecisionRegistered(FResponsibilityDecision Decision);

	UFUNCTION()
	void HandleErrorsUpdated();

	UFUNCTION()
	void HandleEvaluationCompleted(int32 EvaluatedCount);

private:
	UResponsibilitySubsystem* GetResponsibility() const;
	void RebuildDecisionList();
	void RefreshDetails();
	void RefreshAudit();
	void SetSelectedIndex(int32 NewIndex);

	TWeakObjectPtr<UResponsibilitySubsystem> BoundSubsystem;
	int32 SelectedIndex = INDEX_NONE;

	// Cache do NativePaint (pasek integralności i trafności).
	bool bCachedChainValid = true;
	float CachedAccuracy = 1.0f;
	int32 CachedPendingDue = 0;
	int32 CachedErrorCount = 0;
	bool bCachedCoreReachable = false;
};
