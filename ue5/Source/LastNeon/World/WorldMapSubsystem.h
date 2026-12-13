#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LastNeonTypes.h"
#include "WorldMapTypes.h"
#include "WorldMapSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPlayerRegionChanged, ELastNeonRegion, OldRegion, ELastNeonRegion, NewRegion);

/**
 * Mapa świata Meta Universum — podsystem świata Last Neon.
 *
 * Trzyma definicje 5 regionów Polski (granice 80000 x 80000 cm, biomy,
 * POI, punkty startowe, sąsiedztwa) i odpowiada na pytania przestrzenne:
 * w którym regionie jest punkt, gdzie spawnować, czy punkt leży
 * w strefie sejsmicznej. Śledzi region lokalnego gracza (timer co 2 s)
 * i przy zmianie regionu aktualizuje UWeatherSubsystem::PlayerRegion
 * oraz broadcastuje OnPlayerRegionChanged (generator świata i system
 * sejsmiczny podpinają się pod ten delegat).
 *
 * Układ mapy (+X = północ, +Y = wschód), środki regionów:
 *   Gdańsk        ( 80000,     0)  północ, wybrzeże
 *   Wrocław       (     0, -80000)  zachód, dolina Odry
 *   Warszawa      (     0,  80000)  centrum-wschód, neonowe pustkowie
 *   Bielsko-Biała (-80000,     0)  południe, góry — region startowy
 *   Kraków        (-80000,  80000)  południe-wschód, ruiny miasta
 * Komórki siatki bez regionu (środek i narożniki) to dzicz buforowa —
 * GetRegionAtLocation przypisuje je do najbliższego regionu.
 *
 * Sejsmika: strefą sejsmiczną jest region, którego ŻYWA aktywność
 * sejsmiczna w UNeonWorldSubsystem jest > 0 (startowo Kraków 5,
 * Warszawa 7, Gdańsk 3; Bielsko-Biała i Wrocław 0 — bezpieczne).
 * NEON przesuwa aktywność w cyklach ewolucji, więc IsLocationInSeismicZone
 * zawsze pyta NEON-a, a definicja regionu jest tylko fallbackiem.
 */
UCLASS()
class LASTNEON_API UWorldMapSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Region, w którym przebywa lokalny gracz (aktualizowany co 2 s). */
	UPROPERTY(BlueprintReadOnly, Category = "WorldMap")
	ELastNeonRegion CurrentPlayerRegion = ELastNeonRegion::BielskoBiala;

	/** Zmiana regionu gracza (generator świata, system sejsmiczny, UI). */
	UPROPERTY(BlueprintAssignable, Category = "WorldMap")
	FOnPlayerRegionChanged OnPlayerRegionChanged;

	// --- Zapytania przestrzenne (API współdzielone z systemem sejsmicznym) ---

	/**
	 * Region, którego Bounds zawiera punkt (przynależność liczona w XY,
	 * wysokość nie ma znaczenia). Punkt poza wszystkimi regionami
	 * (dzicz buforowa) trafia do regionu o najbliższym centrum.
	 */
	UFUNCTION(BlueprintPure, Category = "WorldMap")
	ELastNeonRegion GetRegionAtLocation(FVector Location) const;

	/** Środek regionu (Z = wysokość odniesienia terenu). */
	UFUNCTION(BlueprintPure, Category = "WorldMap")
	FVector GetRegionCenter(ELastNeonRegion Region) const;

	/** Losowy punkt w Bounds regionu; Z ustawiane na Center.Z. */
	UFUNCTION(BlueprintCallable, Category = "WorldMap")
	FVector GetRandomPointInRegion(ELastNeonRegion Region, FRandomStream& Stream) const;

	/**
	 * Definicja regionu — wersja bezpieczna (Blueprint + C++).
	 * Zwraca false, gdy region nie ma definicji (nie powinno się zdarzyć
	 * dla 5 regionów startowych).
	 */
	UFUNCTION(BlueprintPure, Category = "WorldMap")
	bool GetRegionDefinition(ELastNeonRegion Region, FRegionDefinition& OutDefinition) const;

	/**
	 * Definicja regionu — prosta wersja C++ (referencja do definicji
	 * podsystemu; dla nieznanego regionu zwraca statyczną definicję
	 * domyślną). Nie trzymaj referencji między wywołaniami Initialize.
	 */
	const FRegionDefinition& GetRegionDefinitionRef(ELastNeonRegion Region) const;

	/** Wszystkie POI regionu (także nieaktywne sejsmicznie). */
	UFUNCTION(BlueprintPure, Category = "WorldMap")
	TArray<FWorldPOI> GetPOIsInRegion(ELastNeonRegion Region) const;

	/**
	 * POI regionu aktywne w bieżącym stanie świata: POI z
	 * bSeismicZoneOnly są pomijane, gdy region nie jest strefą sejsmiczną.
	 */
	UFUNCTION(BlueprintPure, Category = "WorldMap")
	TArray<FWorldPOI> GetActivePOIsInRegion(ELastNeonRegion Region) const;

	/** POI o podanej nazwie technicznej; brak = false. */
	UFUNCTION(BlueprintPure, Category = "WorldMap")
	bool FindPOI(FName Name, FWorldPOI& OutPOI) const;

	/** POI o podanej nazwie; brak = POI domyślne (Name = NAME_None). */
	UFUNCTION(BlueprintPure, Category = "WorldMap")
	FWorldPOI GetPOI(FName Name) const;

	/** Regiony sąsiadujące geograficznie (streaming świata). */
	UFUNCTION(BlueprintPure, Category = "WorldMap")
	TArray<ELastNeonRegion> GetNeighborRegions(ELastNeonRegion Region) const;

	/** Punkt startowy regionu (przy obozie); fallback: centrum regionu. */
	UFUNCTION(BlueprintPure, Category = "WorldMap")
	FVector GetSpawnPointForRegion(ELastNeonRegion Region) const;

	/**
	 * Czy punkt leży w strefie sejsmicznej: region punktu ma żywą
	 * aktywność sejsmiczną > 0 wg UNeonWorldSubsystem (fallback:
	 * BaseSeismicActivity z definicji regionu). Tylko tam trzęsienia
	 * ziemi i szczeliny runiczne.
	 */
	UFUNCTION(BlueprintPure, Category = "WorldMap|Seismic")
	bool IsLocationInSeismicZone(FVector Location) const;

	/** Żywa aktywność sejsmiczna regionu 0-10 (NEON, fallback: definicja). */
	UFUNCTION(BlueprintPure, Category = "WorldMap|Seismic")
	int32 GetRegionSeismicActivity(ELastNeonRegion Region) const;

	/** Czy region jest aktualnie strefą sejsmiczną. */
	UFUNCTION(BlueprintPure, Category = "WorldMap|Seismic")
	bool IsRegionSeismic(ELastNeonRegion Region) const { return GetRegionSeismicActivity(Region) > 0; }

	// --- Stan regionu i śledzenie gracza ---

	/**
	 * Żywy stan regionu z UNeonWorldSubsystem; bez NEON-a zwraca stan
	 * zbudowany z wartości Base* definicji regionu.
	 */
	UFUNCTION(BlueprintPure, Category = "WorldMap")
	FNeonRegionState GetLiveRegionState(ELastNeonRegion Region) const;

	/** Wszystkie regiony mapy w kolejności enuma. */
	UFUNCTION(BlueprintPure, Category = "WorldMap")
	TArray<ELastNeonRegion> GetAllRegions() const { return AllRegions; }

	/** Region lokalnego gracza (śledzony timerem co 2 s). */
	UFUNCTION(BlueprintPure, Category = "WorldMap")
	ELastNeonRegion GetCurrentPlayerRegion() const { return CurrentPlayerRegion; }

	/**
	 * Ustawia region gracza (GameMode przy spawnie, tracker co 2 s).
	 * Przy zmianie: aktualizuje UWeatherSubsystem::PlayerRegion
	 * i broadcastuje OnPlayerRegionChanged. Pierwsze ustawienie po
	 * starcie świata nie broadcastuje (brak poprzedniego regionu).
	 */
	UFUNCTION(BlueprintCallable, Category = "WorldMap")
	void SetCurrentPlayerRegion(ELastNeonRegion NewRegion);

private:
	/** Buduje definicje 5 regionów Polski (siatka, POI, sąsiedztwa). */
	void BuildRegionDefinitions();

	/** Timer co 2 s: region gracza z pozycji lokalnego pawna. */
	void UpdatePlayerRegion();

	/** Czy punkt XY leży w Bounds regionu (wysokość ignorowana). */
	static bool IsPointInRegionXY(const FRegionDefinition& Definition, const FVector& Location);

	TMap<ELastNeonRegion, FRegionDefinition> RegionDefinitions;
	TArray<ELastNeonRegion> AllRegions;

	FTimerHandle RegionTrackingTimer;
	bool bHasPlayerRegion = false;
};
