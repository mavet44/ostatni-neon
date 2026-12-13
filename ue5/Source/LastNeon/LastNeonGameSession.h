#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameSession.h"
#include "LastNeonTypes.h"
#include "LastNeonGameSession.generated.h"

/**
 * Sesja sieciowa Last Neon (istnieje tylko na serwerze/listen-hoście):
 * limit graczy, nazwa serwera, logowanie wejść/wyjść oraz travel
 * między regionami Meta Universum. Świat to jedna mapa
 * (L_Poland_MetaUniversum, docelowo World Partition); region wybiera
 * opcja URL "?Region=..." przy ServerTravel — przyszłość: osobne
 * serwery per kraj z travelami między nimi.
 */
UCLASS()
class LASTNEON_API ALastNeonGameSession : public AGameSession
{
	GENERATED_BODY()

public:
	ALastNeonGameSession();

	/** Nazwa serwera pokazywana graczom (przeglądarka serwerów w przyszłości). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LastNeon")
	FString ServerName = TEXT("Last Neon — Meta Universum (Polska)");

	/** Mapa świata Meta Universum (jedna mapa, regiony jako strefy/spawny). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LastNeon")
	FString WorldMapPath = TEXT("/Game/Maps/L_Poland_MetaUniversum");

	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void PostLogout(APlayerController* Exiting) override;
	virtual bool CanServerTravel(const FString& URL, FString& ErrorMessage) override;

	/**
	 * Przenieś całą sesję do regionu (ServerTravel z opcją Region).
	 * Tylko serwer; wszyscy klienci podróżują razem z hostem.
	 */
	UFUNCTION(BlueprintCallable, Category = "LastNeon")
	void TravelToRegion(ELastNeonRegion Region);

	/** URL travela dla regionu, np. "/Game/Maps/L_Poland_MetaUniversum?Region=Krakow". */
	UFUNCTION(BlueprintPure, Category = "LastNeon")
	FString GetRegionTravelURL(ELastNeonRegion Region) const;

	/** Odczytaj region z opcji URL travela (np. OptionsString w GameMode). */
	UFUNCTION(BlueprintPure, Category = "LastNeon")
	static bool ParseRegionOption(const FString& Options, ELastNeonRegion& OutRegion);

	/** Liczba graczy aktualnie w sesji. */
	UFUNCTION(BlueprintPure, Category = "LastNeon")
	int32 GetCurrentPlayerCount() const { return CurrentPlayerCount; }

private:
	/** Licznik graczy w sesji (PostLogin/PostLogout) — do logów i limitów. */
	int32 CurrentPlayerCount = 0;
};
