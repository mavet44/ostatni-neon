#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "LastNeonGameMode.generated.h"

class ALastNeonCharacter;

/**
 * GameMode Last Neon: spawn gracza w wybranym regionie Meta Universum,
 * klasy postaci, wersja administracyjna Marcusa (Echo), zapis postępu.
 * Multiplayer: GameMode istnieje tylko na serwerze (dedykowanym/listen)
 * i w single-playerze — to tu serwer wypełnia PlayerState z konta,
 * startuje zegar świata i łączy się z rdzeniem NEON-a.
 */
UCLASS()
class LASTNEON_API ALastNeonGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ALastNeonGameMode();

	virtual void BeginPlay() override;
	virtual void OnPostLogin(AController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;

	/**
	 * Wybór punktu startowego: PlayerStart z tagiem równym nazwie regionu
	 * startowego konta (np. "BielskoBiala" — patrz GetLastNeonRegionTagName).
	 * Bez konta albo bez pasującego PlayerStart: zachowanie bazowe (Super).
	 * Mapa musi mieć co najmniej jeden PlayerStart z tagiem każdego regionu.
	 */
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

	/** Zapis postępu gracza na jego konto. */
	UFUNCTION(BlueprintCallable, Category = "LastNeon")
	void SavePlayerProgress(APawn* PlayerPawn);

	/** Wczytanie postępu gracza z konta (jeśli istnieje). */
	UFUNCTION(BlueprintCallable, Category = "LastNeon")
	void LoadPlayerProgress(APawn* PlayerPawn);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LastNeon")
	TSubclassOf<AActor> EchoCompanionClass;

	/** Limit klatek: stabilne 30 FPS (docelowo na telefonach). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LastNeon")
	float TargetFrameRate = 30.0f;

	/**
	 * Nadpisanie adresu rdzenia NEON-a (np. "http://127.0.0.1:8777").
	 * Puste = wartość z NeonWorldSubsystem. Na serwerze dedykowanym
	 * ustawiane z linii komend: -NeonCore=http://127.0.0.1:8777
	 * Z rdzeniem łączy się wyłącznie serwer gry — klienci nigdy.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LastNeon|Multiplayer")
	FString NeonCoreEndpointOverride;

private:
	/** Ustal adres rdzenia NEON-a (linia komend > właściwość) i przekaż do podsystemu. */
	void ApplyNeonCoreEndpoint();

	/** Serwer: wypełnij PlayerState gracza danymi konta i komponentów postaci. */
	void FillPlayerState(AController* NewPlayer, ALastNeonCharacter* Character);
};
