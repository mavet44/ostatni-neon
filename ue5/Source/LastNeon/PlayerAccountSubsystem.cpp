#include "PlayerAccountSubsystem.h"
#include "LastNeonSaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/SecureHash.h"

static const FString AccountSlotName = TEXT("LastNeonAccounts");

void UPlayerAccountSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadAccounts();
}

void UPlayerAccountSubsystem::LoadAccounts()
{
	Accounts.Reset();
	if (UGameplayStatics::DoesSaveGameExist(AccountSlotName, 0))
	{
		if (ULastNeonAccountStore* Store = Cast<ULastNeonAccountStore>(UGameplayStatics::LoadGameFromSlot(AccountSlotName, 0)))
		{
			Accounts = Store->Accounts;
		}
	}
}

void UPlayerAccountSubsystem::SaveAccounts()
{
	ULastNeonAccountStore* Store = Cast<ULastNeonAccountStore>(UGameplayStatics::CreateSaveGameObject(ULastNeonAccountStore::StaticClass()));
	Store->Accounts = Accounts;
	UGameplayStatics::SaveGameToSlot(Store, AccountSlotName, 0);
}

FString UPlayerAccountSubsystem::HashPassword(const FString& Username, const FString& Password)
{
	const FString Salted = Username.ToLower() + TEXT("::LastNeon::") + Password;
	return FMD5::HashAnsiString(TCHAR_TO_ANSI(*Salted));
}

FPlayerAccount* UPlayerAccountSubsystem::FindAccount(const FString& Username)
{
	for (FPlayerAccount& Account : Accounts)
	{
		if (Account.Username.Equals(Username, ESearchCase::IgnoreCase))
		{
			return &Account;
		}
	}
	return nullptr;
}

bool UPlayerAccountSubsystem::CreateAccount(const FString& Username, const FString& Password, ELastNeonClass PrimaryClass, ELastNeonRegion StartRegion)
{
	if (Username.TrimStartAndEnd().IsEmpty() || Password.Len() < 4)
	{
		OnAccountResult.Broadcast(false, TEXT("Nazwa gracza i hasło (min. 4 znaki) są wymagane."));
		return false;
	}
	if (FindAccount(Username))
	{
		OnAccountResult.Broadcast(false, TEXT("Konto o tej nazwie już istnieje."));
		return false;
	}

	FPlayerAccount NewAccount;
	NewAccount.Username = Username;
	NewAccount.PasswordHash = HashPassword(Username, Password);
	NewAccount.PrimaryClass = PrimaryClass;
	NewAccount.StartRegion = StartRegion;
	NewAccount.CreatedAt = FDateTime::Now();
	// Konto admina Marcusa — wersja administracyjna gry.
	NewAccount.bIsAdmin = Username.Equals(TEXT("Marcus"), ESearchCase::IgnoreCase);

	Accounts.Add(NewAccount);
	SaveAccounts();

	CurrentAccount = NewAccount;
	bLoggedIn = true;
	OnAccountResult.Broadcast(true, TEXT("Konto utworzone. Witaj w Meta Universum."));
	return true;
}

bool UPlayerAccountSubsystem::Login(const FString& Username, const FString& Password)
{
	FPlayerAccount* Account = FindAccount(Username);
	if (!Account || Account->PasswordHash != HashPassword(Username, Password))
	{
		OnAccountResult.Broadcast(false, TEXT("Błędna nazwa gracza lub hasło."));
		return false;
	}

	CurrentAccount = *Account;
	bLoggedIn = true;
	OnAccountResult.Broadcast(true, TEXT("Zalogowano."));
	return true;
}

void UPlayerAccountSubsystem::Logout()
{
	bLoggedIn = false;
	CurrentAccount = FPlayerAccount();
}

void UPlayerAccountSubsystem::LoginAsGuest()
{
	CurrentAccount = FPlayerAccount();
	CurrentAccount.Username = TEXT("Gość");
	CurrentAccount.PrimaryClass = ELastNeonClass::Zlomiarz;
	bLoggedIn = true;
	OnAccountResult.Broadcast(true, TEXT("Tryb gościa — postęp nie jest zapisywany na koncie."));
}
