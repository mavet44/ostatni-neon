#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "LastNeonTypes.h"
#include "LastNeonPlayerState.generated.h"

class ALastNeonCharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPlayerFatePathChanged, EFatePath, NewPath, float, MoralityScore);

/**
 * Stan gracza Last Neon widoczny dla wszystkich w sesji (PlayerState
 * replikuje się do każdego klienta): konto, rola admina, ścieżka losu,
 * moralność, poziom i bieżący region. Źródło prawdy: serwer — wartości
 * ustawia GameMode z konta i komponentów postaci; klienci tylko czytają
 * (tablica graczy, UI losu, znaczniki na minimapie).
 */
UCLASS()
class LASTNEON_API ALastNeonPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	ALastNeonPlayerState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Nazwa konta gracza (login). Ustawia serwer przy logowaniu. */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_AccountName, Category = "LastNeon")
	FString AccountName;

	/** Konto administracyjne Marcusa (wersja admina: Echo, czat z NEON-em). */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "LastNeon")
	bool bIsAdminAccount = false;

	/** Bieżąca ścieżka losu wynikająca z czynów (czysty/neutralny/winny). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_FatePath, Category = "LastNeon")
	EFatePath FatePath = EFatePath::Neutral;

	/** Wynik moralności -100..+100 (kopia z FateComponent postaci). */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "LastNeon")
	float MoralityScore = 0.0f;

	/** Poziom postaci (kopia z ProgressionComponent). */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "LastNeon")
	int32 PlayerLevel = 1;

	/** Region, w którym gracz aktualnie przebywa (spawn/travel). */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "LastNeon")
	ELastNeonRegion CurrentRegion = ELastNeonRegion::BielskoBiala;

	UPROPERTY(BlueprintAssignable, Category = "LastNeon")
	FOnPlayerFatePathChanged OnFatePathChanged;

	/** Serwer: dane konta po zalogowaniu (nazwa, admin, region startowy). */
	UFUNCTION(BlueprintCallable, Category = "LastNeon")
	void SetAccountInfo(const FString& InAccountName, bool bInIsAdmin, ELastNeonRegion InRegion);

	/** Serwer: odśwież los i poziom z komponentów postaci (po wczytaniu zapisu i po czynach). */
	UFUNCTION(BlueprintCallable, Category = "LastNeon")
	void UpdateFromComponents(ALastNeonCharacter* Character);

	/** Serwer: zmień bieżący region (po travelu między regionami). */
	UFUNCTION(BlueprintCallable, Category = "LastNeon")
	void SetCurrentRegion(ELastNeonRegion InRegion);

protected:
	/** Klient: nazwa konta z serwera — zsynchronizuj wyświetlaną nazwę gracza. */
	UFUNCTION()
	void OnRep_AccountName();

	/** Klient: ścieżka losu zmieniła się — powiadom UI. */
	UFUNCTION()
	void OnRep_FatePath();
};
