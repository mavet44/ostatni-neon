#include "UI/LoginWidget.h"
#include "Components/EditableTextBox.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/ComboBoxString.h"
#include "PlayerAccountSubsystem.h"

void ULoginWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (PasswordBox)
	{
		PasswordBox->SetIsPassword(true);
	}

	FillClassCombo();
	FillRegionCombo();

	if (LoginButton) LoginButton->OnClicked.AddDynamic(this, &ULoginWidget::HandleLoginClicked);
	if (CreateAccountButton) CreateAccountButton->OnClicked.AddDynamic(this, &ULoginWidget::HandleCreateAccountClicked);
	if (GuestButton) GuestButton->OnClicked.AddDynamic(this, &ULoginWidget::HandleGuestClicked);

	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UPlayerAccountSubsystem* Accounts = GameInstance->GetSubsystem<UPlayerAccountSubsystem>())
		{
			Accounts->OnAccountResult.AddDynamic(this, &ULoginWidget::HandleAccountResult);
			bAccountDelegateBound = true;
		}
	}

	SetErrorText(FString());
}

void ULoginWidget::NativeDestruct()
{
	if (bAccountDelegateBound)
	{
		if (UGameInstance* GameInstance = GetGameInstance())
		{
			if (UPlayerAccountSubsystem* Accounts = GameInstance->GetSubsystem<UPlayerAccountSubsystem>())
			{
				Accounts->OnAccountResult.RemoveDynamic(this, &ULoginWidget::HandleAccountResult);
			}
		}
		bAccountDelegateBound = false;
	}
	Super::NativeDestruct();
}

void ULoginWidget::FillClassCombo()
{
	if (!ClassCombo)
	{
		return;
	}
	ClassCombo->ClearOptions();
	// Kolejność zgodna z GetSelectedClass (bez ELastNeonClass::None).
	ClassCombo->AddOption(TEXT("Złomiarz"));
	ClassCombo->AddOption(TEXT("Runomanta"));
	ClassCombo->AddOption(TEXT("Łowca"));
	ClassCombo->AddOption(TEXT("Technik"));
	ClassCombo->AddOption(TEXT("Medyk"));
	ClassCombo->AddOption(TEXT("Wojownik"));
	ClassCombo->AddOption(TEXT("Technomanta (Echo)"));
	ClassCombo->SetSelectedIndex(1); // Runomanta — klasa startowa gry
}

void ULoginWidget::FillRegionCombo()
{
	if (!RegionCombo)
	{
		return;
	}
	RegionCombo->ClearOptions();
	RegionCombo->AddOption(TEXT("Bielsko-Biała"));
	RegionCombo->AddOption(TEXT("Kraków"));
	RegionCombo->AddOption(TEXT("Wrocław"));
	RegionCombo->AddOption(TEXT("Warszawa"));
	RegionCombo->AddOption(TEXT("Gdańsk"));
	RegionCombo->SetSelectedIndex(0);
}

ELastNeonClass ULoginWidget::GetSelectedClass() const
{
	static const ELastNeonClass Classes[] = {
		ELastNeonClass::Zlomiarz,
		ELastNeonClass::Runomanta,
		ELastNeonClass::Lowca,
		ELastNeonClass::Technik,
		ELastNeonClass::Medyk,
		ELastNeonClass::Wojownik,
		ELastNeonClass::Technomanta
	};
	const int32 Index = ClassCombo ? ClassCombo->GetSelectedIndex() : 1;
	if (Index >= 0 && Index < UE_ARRAY_COUNT(Classes))
	{
		return Classes[Index];
	}
	return ELastNeonClass::Runomanta;
}

ELastNeonRegion ULoginWidget::GetSelectedRegion() const
{
	static const ELastNeonRegion Regions[] = {
		ELastNeonRegion::BielskoBiala,
		ELastNeonRegion::Krakow,
		ELastNeonRegion::Wroclaw,
		ELastNeonRegion::Warszawa,
		ELastNeonRegion::Gdansk
	};
	const int32 Index = RegionCombo ? RegionCombo->GetSelectedIndex() : 0;
	if (Index >= 0 && Index < UE_ARRAY_COUNT(Regions))
	{
		return Regions[Index];
	}
	return ELastNeonRegion::BielskoBiala;
}

void ULoginWidget::SetErrorText(const FString& Message)
{
	if (ErrorText)
	{
		ErrorText->SetText(FText::FromString(Message));
	}
}

void ULoginWidget::HandleLoginClicked()
{
	UGameInstance* GameInstance = GetGameInstance();
	UPlayerAccountSubsystem* Accounts = GameInstance ? GameInstance->GetSubsystem<UPlayerAccountSubsystem>() : nullptr;
	if (!Accounts || !UsernameBox || !PasswordBox)
	{
		SetErrorText(TEXT("System kont niedostępny."));
		return;
	}
	const FString Username = UsernameBox->GetText().ToString().TrimStartAndEnd();
	const FString Password = PasswordBox->GetText().ToString();
	if (Username.IsEmpty() || Password.IsEmpty())
	{
		SetErrorText(TEXT("Podaj nazwę gracza i hasło."));
		return;
	}
	Accounts->Login(Username, Password); // wynik przez HandleAccountResult
}

void ULoginWidget::HandleCreateAccountClicked()
{
	UGameInstance* GameInstance = GetGameInstance();
	UPlayerAccountSubsystem* Accounts = GameInstance ? GameInstance->GetSubsystem<UPlayerAccountSubsystem>() : nullptr;
	if (!Accounts || !UsernameBox || !PasswordBox)
	{
		SetErrorText(TEXT("System kont niedostępny."));
		return;
	}
	const FString Username = UsernameBox->GetText().ToString().TrimStartAndEnd();
	const FString Password = PasswordBox->GetText().ToString();
	if (Username.IsEmpty() || Password.Len() < 4)
	{
		SetErrorText(TEXT("Nazwa gracza i hasło (min. 4 znaki) są wymagane."));
		return;
	}
	Accounts->CreateAccount(Username, Password, GetSelectedClass(), GetSelectedRegion());
}

void ULoginWidget::HandleGuestClicked()
{
	UGameInstance* GameInstance = GetGameInstance();
	UPlayerAccountSubsystem* Accounts = GameInstance ? GameInstance->GetSubsystem<UPlayerAccountSubsystem>() : nullptr;
	if (!Accounts)
	{
		SetErrorText(TEXT("System kont niedostępny."));
		return;
	}
	Accounts->LoginAsGuest();
}

void ULoginWidget::HandleAccountResult(bool bSuccess, FString Message)
{
	if (bSuccess)
	{
		SetErrorText(FString());
		OnLoginSuccess.Broadcast();
	}
	else
	{
		SetErrorText(Message);
	}
}
