#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ContractTypes.h"
#include "Interfaces/IHttpRequest.h"
#include "ContractComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnContractsUpdated);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnContractCompleted, FName, ContractId, float, RewardCoins);

/**
 * Kariery gracza: łowca nagród i płatny zabójca gildii. Kontrakty
 * generuje, przyjmuje i weryfikuje rdzeń NEON-a (NEON zna prawdę
 * o zabójstwach — weryfikacja karmiczna z historii czynów):
 *   GET  /contracts?player=Marcus
 *   POST /contracts/accept   {player, contract_id}
 *   POST /contracts/complete {player, contract_id}
 * Offline (bez rdzenia) komponent pokazuje lokalny fallback: kontrakty
 * łowcy z aktywnych nagród reputacji (ReputationSubsystem).
 *
 * Tablice ogłoszeń (BountyBoardActor w miastach i portach) otwierają UI
 * kontraktów; kryjówki gildii (GuildHideoutActor) oferują zlecenia
 * i trucizny. Pojmanie winnego żywcem: CaptureGuiltyAlive przy
 * obezwładnionym celu (niskie HP) — większa nagroda i lepsza karma.
 */
UCLASS(ClassGroup = (LastNeon), meta = (BlueprintSpawnableComponent))
class LASTNEON_API UContractComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UContractComponent();

	/** Pobiera kontrakty i karierę z rdzenia NEON-a (GET /contracts). */
	UFUNCTION(BlueprintCallable, Category = "Contract")
	void RefreshContracts();

	UFUNCTION(BlueprintPure, Category = "Contract")
	TArray<FContract> GetBoardContracts() const { return BoardContracts; }

	UFUNCTION(BlueprintPure, Category = "Contract")
	TArray<FContract> GetGuildContracts() const { return GuildContracts; }

	UFUNCTION(BlueprintPure, Category = "Contract")
	TArray<FContract> GetAcceptedContracts() const;

	UFUNCTION(BlueprintPure, Category = "Contract")
	FCareerState GetCareer() const { return Career; }

	UFUNCTION(BlueprintPure, Category = "Contract")
	bool GetContract(FName ContractId, FContract& OutContract) const;

	/** Przyjmuje kontrakt (POST /contracts/accept). */
	UFUNCTION(BlueprintCallable, Category = "Contract")
	void AcceptContract(FName ContractId);

	/**
	 * Zgłasza wykonanie kontraktu (POST /contracts/complete). Rdzeń
	 * weryfikuje czyn w historii zabójstw gracza: łowca dostaje nagrodę
	 * i dobrą karmę, zabójca cichą premię i złą karmę (powrót w czasie).
	 */
	UFUNCTION(BlueprintCallable, Category = "Contract")
	void CompleteContract(FName ContractId);

	/**
	 * Pojmanie winnego żywcem: cel musi być obezwładniony (HP <= 25%)
	 * i winny (aktywna nagroda / kontrakt). Rejestruje czyn
	 * CapturedGuiltyAlive — większa nagroda i lepsza karma niż zabójstwo.
	 */
	UFUNCTION(BlueprintCallable, Category = "Contract")
	bool CaptureGuiltyAlive(AActor* Target);

	/** Czy cel jest celem aktywnego kontraktu gracza. */
	UFUNCTION(BlueprintPure, Category = "Contract")
	bool IsContractTarget(AActor* Target) const;

	UPROPERTY(BlueprintAssignable, Category = "Contract")
	FOnContractsUpdated OnContractsUpdated;

	UPROPERTY(BlueprintAssignable, Category = "Contract")
	FOnContractCompleted OnContractCompleted;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Contract")
	TArray<FContract> BoardContracts;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Contract")
	TArray<FContract> GuildContracts;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Contract")
	FCareerState Career;

	/** Adres rdzenia NEON-a (jak NeonWorldSubsystem). */
	UPROPERTY(EditAnywhere, Category = "Contract")
	FString NeonCoreEndpoint = TEXT("http://127.0.0.1:8777");

private:
	FString GetPlayerName() const;
	void SendContractRequest(const FString& Path, const FString& Verb, const FString& Body,
		void (UContractComponent::*Callback)(FHttpRequestPtr, FHttpResponsePtr, bool));
	void OnContractsResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void OnAcceptResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void OnCompleteResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void ParseContractsJson(const TSharedPtr<FJsonObject>& Root);
	FContract ParseContractJson(const TSharedPtr<FJsonObject>& Object, EContractKind Kind) const;
	/** Offline: kontrakty łowcy z nagród reputacji (bez rdzenia). */
	void BuildOfflineBoard();
	FContract* FindContractMutable(FName ContractId);
};
