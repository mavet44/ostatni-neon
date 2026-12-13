#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "LastNeonTypes.h"
#include "PlayerAccountSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnAccountResult, bool, bSuccess, FString, Message);

/**
 * Konta graczy. Beta: konta lokalne w zapisie gry.
 * Admin Marcus ma wersję administracyjną (hybryda Runomanta-Łowca + Echo).
 * Produkcja: ten sam interfejs podepnie backend kont (REST) — patrz docs/UE5_PLAN.md.
 */
UCLASS()
class LASTNEON_API UPlayerAccountSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UPROPERTY(BlueprintAssignable, Category = "Account")
	FOnAccountResult OnAccountResult;

	UFUNCTION(BlueprintCallable, Category = "Account")
	bool CreateAccount(const FString& Username, const FString& Password, ELastNeonClass PrimaryClass, ELastNeonRegion StartRegion);

	UFUNCTION(BlueprintCallable, Category = "Account")
	bool Login(const FString& Username, const FString& Password);

	UFUNCTION(BlueprintCallable, Category = "Account")
	void Logout();

	UFUNCTION(BlueprintCallable, Category = "Account")
	void LoginAsGuest();

	UFUNCTION(BlueprintPure, Category = "Account")
	bool IsLoggedIn() const { return bLoggedIn; }

	UFUNCTION(BlueprintPure, Category = "Account")
	FPlayerAccount GetCurrentAccount() const { return CurrentAccount; }

	UFUNCTION(BlueprintPure, Category = "Account")
	bool IsAdmin() const { return bLoggedIn && CurrentAccount.bIsAdmin; }

private:
	void LoadAccounts();
	void SaveAccounts();
	static FString HashPassword(const FString& Username, const FString& Password);
	FPlayerAccount* FindAccount(const FString& Username);

	TArray<FPlayerAccount> Accounts;
	FPlayerAccount CurrentAccount;
	bool bLoggedIn = false;
};
