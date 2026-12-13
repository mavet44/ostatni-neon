#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "LastNeonTypes.h"
#include "LastNeonPlayerController.generated.h"

class USpatialProgramSubsystem;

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

	/** QPY SPATIAL: pokaż program przestrzenny NEON-a w świecie. */
	UFUNCTION(Exec, BlueprintCallable, Category = "LastNeon|Admin|QPY")
	void NeonQPYShow();

	/** QPY SPATIAL: ukryj wizualizację programu przestrzennego. */
	UFUNCTION(Exec, BlueprintCallable, Category = "LastNeon|Admin|QPY")
	void NeonQPYHide();

	/** QPY SPATIAL: ewaluuj program przy pozycji Marcusa. */
	UFUNCTION(Exec, BlueprintCallable, Category = "LastNeon|Admin|QPY")
	void NeonQPYEvaluate();

	/**
	 * QPY SPATIAL: postaw węzeł w miejscu Marcusa.
	 * Konsola: NeonQPYAddNode Field Seismic 750
	 * Typy: Sensor, Field, Rule, Gate, Action, Path, Forecast, Memory, Quest, SafetyGuard.
	 * Domeny: Seismic, Migration, Fate, Weather, QBRAINTime, Evolution, Portal, Admin, Generic.
	 */
	UFUNCTION(Exec, BlueprintCallable, Category = "LastNeon|Admin|QPY")
	void NeonQPYAddNode(FString NodeType, FString Domain, float RadiusMeters);

	/** QPY SPATIAL: połącz węzły krawędzią decyzji. Konsola: NeonQPYConnect fate_deed_sensor fate_quest_gate */
	UFUNCTION(Exec, BlueprintCallable, Category = "LastNeon|Admin|QPY")
	void NeonQPYConnect(FString FromNode, FString ToNode);

	/** QPY SPATIAL: raport konfliktów pól i samokrytyki NEON-a. */
	UFUNCTION(Exec, BlueprintCallable, Category = "LastNeon|Admin|QPY")
	void NeonQPYConflicts();

	/** QPY SPATIAL: status programu przestrzennego NEON-a. */
	UFUNCTION(Exec, BlueprintCallable, Category = "LastNeon|Admin|QPY")
	void NeonQPYStatus();

private:
	bool IsAdminPlayer() const;
	bool ParseRegionName(const FString& RegionName, ELastNeonRegion& OutRegion) const;
	USpatialProgramSubsystem* GetQPY() const;
};
