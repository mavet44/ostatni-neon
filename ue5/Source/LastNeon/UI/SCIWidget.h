#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SCI/SCITypes.h"
#include "SCIWidget.generated.h"

class UTextBlock;

/**
 * Panel admina Self-Critical Intelligence.
 *
 * Pokazuje Marcusowi rejestr twierdzeń NEON-a: statusy, pewność, dowody,
 * krytyki, poprawki i dziennik błędów. Panel jest tylko widokiem; decyzje
 * i weryfikacje wykonuje rdzeń NEON-a przez API /sci/*.
 */
UCLASS()
class LASTNEON_API USCIWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;

	UFUNCTION(BlueprintCallable, Category = "NEON|SCI|Admin")
	void SetSCIState(const TArray<FNeonSCIClaim>& Claims, const TArray<FNeonSCIError>& Errors, const FString& SelfCriticismSentence);

	UFUNCTION(BlueprintCallable, Category = "NEON|SCI|Admin")
	void SetClaims(const TArray<FNeonSCIClaim>& Claims);

	UFUNCTION(BlueprintCallable, Category = "NEON|SCI|Admin")
	void SetErrors(const TArray<FNeonSCIError>& Errors);

	UFUNCTION(BlueprintCallable, Category = "NEON|SCI|Admin")
	void SetSelfCriticismSentence(const FString& Sentence);

	UFUNCTION(BlueprintPure, Category = "NEON|SCI|Admin")
	FString GetClaimsText() const { return CachedClaimsText; }

	UFUNCTION(BlueprintPure, Category = "NEON|SCI|Admin")
	FString GetErrorsText() const { return CachedErrorsText; }

protected:
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SummaryText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ClaimsText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ErrorsText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SelfCriticismText;

private:
	TArray<FNeonSCIClaim> CurrentClaims;
	TArray<FNeonSCIError> CurrentErrors;
	FString CurrentSelfCriticismSentence;
	FString CachedClaimsText;
	FString CachedErrorsText;

	void RebuildText();
	static FString BuildClaimLine(const FNeonSCIClaim& Claim);
	static FString BuildErrorLine(const FNeonSCIError& Error);
};
