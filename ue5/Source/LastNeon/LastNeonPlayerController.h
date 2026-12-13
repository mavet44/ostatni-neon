#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "LastNeonTypes.h"
#include "LastNeonPlayerController.generated.h"

/**
 * Kontroler gracza Last Neon.
 *
 * Zawiera komendy administracyjne Marcusa (admina gry). Komenda
 * NeonEarthquake wywołuje trzęsienie ziemi — wyłącznie w regionach
 * sejsmicznych (decyzja admina: trzęsienia NIE wszędzie, tylko
 * w danych rejonach). Regiony bezpieczne odrzucają komendę.
 */
UCLASS()
class LASTNEON_API ALastNeonPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	/**
	 * Moc admina: wywołuje trzęsienie ziemi o podanej magnitudzie (1-9)
	 * w regionie sejsmicznym. Konsola: NeonEarthquake Krakow 6.5
	 * Dostępna tylko dla konta administracyjnego (Marcus).
	 */
	UFUNCTION(Exec, BlueprintCallable, Category = "LastNeon|Admin")
	void NeonEarthquake(FString RegionName, float Magnitude);

	/** Moc admina: raport sejsmiki świata (regiony sejsmiczne i bezpieczne). */
	UFUNCTION(Exec, BlueprintCallable, Category = "LastNeon|Admin")
	void NeonSeismicStatus();

private:
	bool IsAdminPlayer() const;
	bool ParseRegionName(const FString& RegionName, ELastNeonRegion& OutRegion) const;
};
