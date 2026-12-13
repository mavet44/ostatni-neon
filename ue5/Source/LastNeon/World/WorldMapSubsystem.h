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
 * Archipelag (decyzja Wiktora): 19 regionów na 7 wyspach rozdzielonych
 * morzem — Południowa, Centralna, Zachodnia, Północna, Jezior, Puszczy
 * i Wschodnia. Natura dominuje: lasy, puszcza, rzeki, jeziora i morze;
 * miasta są wyspami cywilizacji w zieleni i wodzie, a brutalistyczne
 * ruiny porasta roślinność. Drogi łączą regiony wewnątrz wyspy; między
 * wyspami podróżuje się statkami z portów (trasy morskie), mostami
 * między bliskimi wyspami oraz portalami NEON-a (rzadka alternatywa).
 * World Partition strumieniuje komórki per wyspa; morze jest otwartą
 * wodą (pływanie, nurkowanie) bez ekranów ładowania. Zwiedzenie
 * archipelagu zajmuje ok. 5 godzin.
 *
 * Układ mapy (+X = północ, +Y = wschód): siatka komórek 200000 cm;
 * środki regionów w BuildRegionDefinitions. Komórki bez regionu to
 * dzicz buforowa przypisywana do najbliższego regionu — gracz nigdy
 * nie jest poza światem.
 *
 * Sejsmika: strefą sejsmiczną jest region o żywej aktywności > 0
 * w UNeonWorldSubsystem (start: Kraków 5, Warszawa 7, Gdańsk 3,
 * Katowice 4, Rzeszów 2; Bielsko-Biała i Wrocław zawsze bezpieczne).
 * NEON przesuwa aktywność w ewolucji, zawsze tylko mniejszość
 * regionów jest sejsmiczna.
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
	 * dla 19 regionów Polski).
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

	// --- Ciągły świat: drogi i portale ---

	/** Wszystkie drogi świata. */
	UFUNCTION(BlueprintPure, Category = "WorldMap|Roads")
	TArray<FWorldRoad> GetAllRoads() const { return Roads; }

	/** Drogi wychodzące z regionu. */
	UFUNCTION(BlueprintPure, Category = "WorldMap|Roads")
	TArray<FWorldRoad> GetRoadsFromRegion(ELastNeonRegion Region) const;

	/**
	 * Trasa drogowa między regionami (BFS po sieci dróg) — podróż
	 * pieszo/pojazdem przez ciągły świat, bez ekranów ładowania.
	 */
	UFUNCTION(BlueprintPure, Category = "WorldMap|Roads")
	bool FindRoadRoute(ELastNeonRegion From, ELastNeonRegion To,
		TArray<ELastNeonRegion>& OutRoute, float& OutLengthCm) const;

	/** Odległość punktu od najbliższej drogi (generator: obiekty nie na drodze). */
	UFUNCTION(BlueprintPure, Category = "WorldMap|Roads")
	float GetDistanceToNearestRoad(FVector Location) const;

	/** Wszystkie trasy portali NEON-a. */
	UFUNCTION(BlueprintPure, Category = "WorldMap|Portals")
	TArray<FPortalRoute> GetPortalRoutes() const { return PortalRoutes; }

	/** Trasa portalu o podanej nazwie; brak = false. */
	UFUNCTION(BlueprintPure, Category = "WorldMap|Portals")
	bool FindPortalRoute(FName PortalName, FPortalRoute& OutRoute) const;

	// --- Archipelag: wyspy, morze, porty, trasy morskie, mosty ---

	/** Wszystkie wyspy archipelagu. */
	UFUNCTION(BlueprintPure, Category = "WorldMap|Archipelago")
	TArray<FIslandDefinition> GetIslands() const { return Islands; }

	/** Definicja wyspy; brak = false. */
	UFUNCTION(BlueprintPure, Category = "WorldMap|Archipelago")
	bool GetIslandDefinition(EIslandId Island, FIslandDefinition& OutDefinition) const;

	/** Wyspa regionu. */
	UFUNCTION(BlueprintPure, Category = "WorldMap|Archipelago")
	EIslandId GetIslandForRegion(ELastNeonRegion Region) const { return ::GetIslandForRegion(Region); }

	/** Regiony wyspy. */
	UFUNCTION(BlueprintPure, Category = "WorldMap|Archipelago")
	TArray<ELastNeonRegion> GetRegionsOnIsland(EIslandId Island) const;

	/** Czy dwa regiony leżą na tej samej wyspie (podróż lądem). */
	UFUNCTION(BlueprintPure, Category = "WorldMap|Archipelago")
	bool IsSameIsland(ELastNeonRegion A, ELastNeonRegion B) const { return GetIslandForRegion(A) == GetIslandForRegion(B); }

	/** Czy punkt leży na lądzie wyspy (region albo pas wybrzeża); inaczej morze. */
	UFUNCTION(BlueprintPure, Category = "WorldMap|Archipelago")
	bool IsLocationOnLand(FVector Location) const;

	/** Czy punkt jest na morzu (pływanie/nurkowanie, mokry gracz i zimno). */
	UFUNCTION(BlueprintPure, Category = "WorldMap|Archipelago")
	bool IsSeaLocation(FVector Location) const { return !IsLocationOnLand(Location); }

	/** Wyspa punktu (najbliższa wyspa dla punktów na morzu). */
	UFUNCTION(BlueprintPure, Category = "WorldMap|Archipelago")
	EIslandId GetIslandAtLocation(FVector Location) const;

	/** Wszystkie porty archipelagu. */
	UFUNCTION(BlueprintPure, Category = "WorldMap|Archipelago")
	TArray<FSeaPort> GetPorts() const { return Ports; }

	/** Porty wyspy. */
	UFUNCTION(BlueprintPure, Category = "WorldMap|Archipelago")
	TArray<FSeaPort> GetPortsOnIsland(EIslandId Island) const;

	/** Najbliższy port punktu (tablica ogłoszeń łowców, statki). */
	UFUNCTION(BlueprintPure, Category = "WorldMap|Archipelago")
	bool GetNearestPort(FVector Location, FSeaPort& OutPort) const;

	/** Wszystkie trasy morskie. */
	UFUNCTION(BlueprintPure, Category = "WorldMap|Archipelago")
	TArray<FSeaRoute> GetSeaRoutes() const { return SeaRoutes; }

	/** Wszystkie mosty między wyspami. */
	UFUNCTION(BlueprintPure, Category = "WorldMap|Archipelago")
	TArray<FIslandBridge> GetBridges() const { return Bridges; }

	/**
	 * Pełna trasa podróży w archipelagu (Dijkstra po czasie): drogi wyspy,
	 * trasy morskie, mosty i opcjonalnie portale NEON-a. Zwraca odcinki
	 * z trybem podróży i łączny czas (sekundy gry).
	 */
	UFUNCTION(BlueprintPure, Category = "WorldMap|Archipelago")
	bool FindTravelRoute(ELastNeonRegion From, ELastNeonRegion To, bool bAllowPortals,
		TArray<FTravelLeg>& OutLegs, float& OutTotalSeconds) const;

	/** Szacowany czas zwiedzenia całego archipelagu (godziny; cel ok. 5 h). */
	UFUNCTION(BlueprintPure, Category = "WorldMap|Archipelago")
	float GetArchipelagoExplorationHours() const;

	/** Granice całego ciągłego świata (suma granic regionów). */
	UFUNCTION(BlueprintPure, Category = "WorldMap")
	FBox GetWorldBounds() const;

	/** Rozmiar regionu w cm (150000 = 1,5 km). */
	UFUNCTION(BlueprintPure, Category = "WorldMap")
	float GetRegionSizeCm() const { return 150000.0f; }

	/**
	 * Obwód świata w metrach. Skala (decyzja admina): świat
	 * 7,5 x 7,5 km = obwód 30 km; przy chodzeniu ok. 6 km/h
	 * (167 cm/s) obejście dookoła pieszo zajmuje ok. 5 godzin.
	 */
	UFUNCTION(BlueprintPure, Category = "WorldMap")
	float GetWorldPerimeterMeters() const;

	/** Szacowany czas obejścia świata dookoła przy danej prędkości (godziny). */
	UFUNCTION(BlueprintPure, Category = "WorldMap")
	float GetEstimatedPerimeterWalkHours(float SpeedCmPerSecond = 167.0f) const;

private:
	/** Buduje definicje 19 regionów Polski, sieć dróg i portale NEON-a. */
	void BuildRoadNetwork();
	void BuildPortalNetwork();
	/** Wyspy, porty, trasy morskie i mosty archipelagu (po regionach i drogach). */
	void BuildSeaNetwork();
	void BuildRegionDefinitions();

	/** Timer co 2 s: region gracza z pozycji lokalnego pawna. */
	void UpdatePlayerRegion();

	/** Czy punkt XY leży w Bounds regionu (wysokość ignorowana). */
	static bool IsPointInRegionXY(const FRegionDefinition& Definition, const FVector& Location);

	TMap<ELastNeonRegion, FRegionDefinition> RegionDefinitions;
	TArray<FWorldRoad> Roads;
	TArray<FPortalRoute> PortalRoutes;
	TArray<FIslandDefinition> Islands;
	TArray<FSeaPort> Ports;
	TArray<FSeaRoute> SeaRoutes;
	TArray<FIslandBridge> Bridges;
	TArray<ELastNeonRegion> AllRegions;

	FTimerHandle RegionTrackingTimer;
	bool bHasPlayerRegion = false;
};
