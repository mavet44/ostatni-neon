#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LastNeonTypes.h"
#include "LoginWidget.generated.h"

class UEditableTextBox;
class UButton;
class UTextBlock;
class UComboBoxString;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnLoginSuccess);

/**
 * Ekran logowania: konto osobiste gracza, nowe konto z wyborem
 * klasy i regionu startowego, albo tryb gościa.
 * Cała logika kont żyje w PlayerAccountSubsystem.
 */
UCLASS()
class LASTNEON_API ULoginWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	/** Logowanie (lub utworzenie konta / gość) zakończone sukcesem. */
	UPROPERTY(BlueprintAssignable, Category = "Menu")
	FOnLoginSuccess OnLoginSuccess;

protected:
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UEditableTextBox> UsernameBox;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UEditableTextBox> PasswordBox;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> LoginButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> CreateAccountButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> GuestButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ErrorText;

	/** Wybór klasy dla nowego konta. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UComboBoxString> ClassCombo;

	/** Wybór regionu startowego dla nowego konta. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UComboBoxString> RegionCombo;

	UFUNCTION()
	void HandleLoginClicked();

	UFUNCTION()
	void HandleCreateAccountClicked();

	UFUNCTION()
	void HandleGuestClicked();

	UFUNCTION()
	void HandleAccountResult(bool bSuccess, FString Message);

private:
	void FillClassCombo();
	void FillRegionCombo();
	ELastNeonClass GetSelectedClass() const;
	ELastNeonRegion GetSelectedRegion() const;
	void SetErrorText(const FString& Message);

	bool bAccountDelegateBound = false;
};
