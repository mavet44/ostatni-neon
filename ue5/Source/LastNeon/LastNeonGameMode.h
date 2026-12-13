#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "LastNeonGameMode.generated.h"

/**
 * GameMode Last Neon: spawn gracza w wybranym regionie Meta Universum,
 * klasy postaci, wersja administracyjna Marcusa (Echo), zapis postępu.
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
};
