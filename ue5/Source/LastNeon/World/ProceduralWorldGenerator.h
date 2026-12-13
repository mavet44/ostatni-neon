#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LastNeonTypes.h"
#include "WorldMapTypes.h"
#include "ProceduralWorldGenerator.generated.h"

class ADestructibleActor;
class UWorldMapSubsystem;
class USceneComponent;

/**
 * Proceduralny generator świata Meta Universum (stawiany na mapie).
 *
 * Wypełnia regiony Polski (etap 4: 19 regionów po 2 x 2 km w jednym
 * ciągłym świecie w stylu GTA 6) obiektami zniszczalnymi (drzewa, skały,
 * ruiny, wraki, kamienie runiczne, klastry budynków miasteczek
 * powiatowych, wraki przy drogach, skały punktów widokowych)
 * i stworzeniami (neonowe wilki, rdzawe golemy, świetliki i kruki
 * runiczne) na podstawie definicji z UWorldMapSubsystem oraz żywego
 * stanu regionów z UNeonWorldSubsystem. Miasta są gęstymi centrami
 * (klastry wokół POI Town centrum miasta), miasteczka i wioski mają
 * mniejsze klastry, a między nimi ciągnie się dzicz, lasy i drogi.
 * Obiekty nie spawnują się na drogach (min. odległość od trasy drogi).
 *
 * Determinizm: układ regionu wynika z FRandomStream o seedzie
 * WorldSeed + indeksRegionu * 100003 + pokolenieŚwiata (NEON).
 * Po powrocie do regionu układ jest identyczny, a obiekty zniszczone
 * przez gracza nie wracają (lista DestroyedIds, ID = Region_Index_Typ,
 * np. "Krakow_12_RuneStone"). Nowe pokolenie świata NEON-a przebudowuje
 * region przy kolejnej aktywacji — świat żyje i ewoluuje.
 *
 * Sejsmika: szczeliny runiczne (RuneStone z tagiem "SeismicCrack")
 * powstają WYŁĄCZNIE w regionach sejsmicznych (żywa aktywność > 0).
 * Bielsko-Biała i Wrocław są startowo bezpieczne — bez szczelin.
 *
 * Streaming: aktywne są region gracza i sąsiedzi do ActiveRegionRadius
 * kroków sąsiedztwa (domyślnie 1). Aktywacja generuje region, dezaktywacja
 * niszczy jego aktorów. UpdateActiveRegions co 5 s oraz od razu przy
 * zmianie regionu gracza (delegat UWorldMapSubsystem).
 *
 * PCG: parametry gęstości poniżej są UPROPERTY, żeby w edytorze można je
 * było stroić bez kompilacji. Docelowo rozmieszczanie roślinności i ruin
 * przejmie graf PCG (Procedural Content Generation) z tymi samymi
 * parametrami wejściowymi (seed, gęstości, wykluczenia POI); ten aktor
 * zostanie wtedy źródłem parametrów i obsługi stworzeń oraz destrukcji.
 */
UCLASS()
class LASTNEON_API AProceduralWorldGenerator : public AActor
{
	GENERATED_BODY()

public:
	AProceduralWorldGenerator();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// --- Konfiguracja generacji ---

	/** Seed świata. Ten sam seed + to samo pokolenie NEON-a = ten sam układ. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldGen")
	int32 WorldSeed = 1337;

	/** Generuj aktywne regiony od razu w BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldGen")
	bool bGenerateOnBeginPlay = true;

	/** Zasięg streamingu: 0 = tylko region gracza, 1 = + sąsiedzi, 2 = + sąsiedzi sąsiadów. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldGen", meta = (ClampMin = "0", ClampMax = "4"))
	int32 ActiveRegionRadius = 1;

	/** Minimalna odległość obiektów od POI i punktów startowych (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldGen")
	float MinPOIDistance = 1500.0f;

	/** Minimalna odległość obiektów od dróg regionu (cm) — droga zostaje przejezdna. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldGen")
	float MinRoadDistance = 900.0f;

	/** Minimalny odstęp między obiektami zniszczalnymi (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldGen")
	float MinObjectSpacing = 700.0f;

	/** Próby znalezienia miejsca dla jednego obiektu. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldGen")
	int32 PlacementAttempts = 10;

	/** Wysokość startu trace'a do terenu nad punktem umieszczenia (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldGen")
	float GroundTraceHeight = 6000.0f;

	/** Limit aktorów na region (wydajność mobilna, cel 30 FPS). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldGen")
	int32 MaxActorsPerRegion = 2600; // region 2x2 km (etap 4)

	// --- Gęstości (strojenie w edytorze / wejścia grafu PCG) ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldGen|Density")
	float TreeDensityMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldGen|Density")
	float RockDensityMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldGen|Density")
	float RuinDensityMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldGen|Density")
	float RuneDensityMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldGen|Density")
	float CreatureDensityMultiplier = 1.0f;

	// --- Klasy do spawnu (fallback: ADestructibleActor / klasy stworzeń gry) ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldGen|Classes")
	TSubclassOf<ADestructibleActor> TreeClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldGen|Classes")
	TSubclassOf<ADestructibleActor> RockClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldGen|Classes")
	TSubclassOf<ADestructibleActor> RuinClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldGen|Classes")
	TSubclassOf<ADestructibleActor> WreckClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldGen|Classes")
	TSubclassOf<ADestructibleActor> RuneStoneClass;

	/** Skały plażowe/klify wybrzeża wyspy (fallback: RockClass). */
	UPROPERTY(EditAnywhere, Category = "ProceduralWorld|Coast")
	TSubclassOf<ADestructibleActor> CoastalRockClass;

	/** Wraki statków przy brzegu (fallback: WreckClass). */
	UPROPERTY(EditAnywhere, Category = "ProceduralWorld|Coast")
	TSubclassOf<ADestructibleActor> BeachWreckClass;

	/** Skrzynie/beczki portowe (fallback: WreckClass). */
	UPROPERTY(EditAnywhere, Category = "ProceduralWorld|Coast")
	TSubclassOf<ADestructibleActor> PortPropClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldGen|Classes")
	TSubclassOf<AActor> WolfClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldGen|Classes")
	TSubclassOf<AActor> GolemClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldGen|Classes")
	TSubclassOf<AActor> FireflyClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldGen|Classes")
	TSubclassOf<AActor> CrowClass;

	// --- API generacji ---

	/** Generuje region (deterministycznie z seeda). Aktywny region jest najpierw czyszczony. */
	UFUNCTION(BlueprintCallable, Category = "WorldGen")
	void GenerateRegion(ELastNeonRegion Region);

	/** Niszczy aktorów regionu (lista zniszczonych obiektów zostaje). */
	UFUNCTION(BlueprintCallable, Category = "WorldGen")
	void ClearRegion(ELastNeonRegion Region);

	/** Aktualizuje zestaw aktywnych regionów wokół gracza (timer co 5 s). */
	UFUNCTION(BlueprintCallable, Category = "WorldGen")
	void UpdateActiveRegions();

	/** Czy region jest aktualnie wygenerowany. */
	UFUNCTION(BlueprintPure, Category = "WorldGen")
	bool IsRegionActive(ELastNeonRegion Region) const { return ActiveRegions.Contains(Region); }

	/** Lista ID obiektów zniszczonych przez gracza (do zapisu gry). */
	UFUNCTION(BlueprintPure, Category = "WorldGen")
	TArray<FString> GetDestroyedIds() const { return DestroyedIds.Array(); }

	/** Przywraca listę zniszczonych obiektów z zapisu gry. */
	UFUNCTION(BlueprintCallable, Category = "WorldGen")
	void SetDestroyedIds(const TArray<FString>& InDestroyedIds);

protected:
	/** Zniszczenie wygenerowanego obiektu: zapisz ID, żeby nie wracał. */
	UFUNCTION()
	void HandleGeneratedObjectDestroyed(AActor* DestroyedObject, AActor* Instigator);

	/** Zmiana regionu gracza: natychmiastowy streaming. */
	UFUNCTION()
	void HandlePlayerRegionChanged(ELastNeonRegion OldRegion, ELastNeonRegion NewRegion);

private:
	/** Rodzaj obiektu zniszczalnego generowanego przez generator. */
	enum class EGeneratedKind : uint8
	{
		Tree,
		Rock,
		Ruin,
		Wreck,
		RuneStone,
		SeismicCrack,
		TownBuilding,
		RoadsideWreck,
		ViewpointRock,
		CoastalRock,
		BeachWreck,
		PortProp
	};

	/** Efektywne liczby obiektów regionu po skalowaniu stanem NEON-a. */
	struct FEffectiveCounts
	{
		int32 Trees = 0;
		int32 Rocks = 0;
		int32 Ruins = 0;
		int32 Wrecks = 0;
		int32 RuneStones = 0;
		int32 SeismicCracks = 0;
		int32 TownBuildings = 0;
		int32 RoadsideWrecks = 0;
		int32 ViewpointRocks = 0;
		int32 Wolves = 0;
		int32 Golems = 0;
		int32 Fireflies = 0;
		int32 Crows = 0;
		int32 CoastalRocks = 0;
		int32 BeachWrecks = 0;
		int32 PortProps = 0;
	};

	UWorldMapSubsystem* GetWorldMap() const;

	/** Pokolenie świata NEON-a (0 bez podsystemu NEON-a). */
	int32 GetWorldGeneration() const;

	FEffectiveCounts ComputeCounts(const FRegionDefinition& Definition, const FNeonRegionState& State) const;

	/** Losowy punkt regionu z dala od POI/spawnów i innych obiektów. */
	bool FindPlacementPoint(const FRegionDefinition& Definition, FRandomStream& Stream,
		const TArray<FVector>& PlacedPoints, FVector& OutLocation) const;

	/** Punkt w pierścieniu wokół POI (golemy przy ruinach, świetliki przy kręgach). */
	bool FindPlacementNearPOI(const FRegionDefinition& Definition, const FWorldPOI& POI,
		float MinDistance, float MaxDistance, FRandomStream& Stream, FVector& OutLocation) const;

	/** Czy punkt jest daleko od dróg (obiekty nie blokują podróży drogą). */
	bool IsFarFromRoads(const FVector& Location) const;

	/** Punkt przy drodze regionu (wraki przydrożne): wzdłuż trasy, obok jezdni. */
	bool FindRoadsidePoint(const FRegionDefinition& Definition, FRandomStream& Stream, FVector& OutLocation) const;

	/** Czy punkt jest wystarczająco daleko od POI i punktów startowych regionu. */
	bool IsFarFromPOIs(const FRegionDefinition& Definition, const FVector& Location) const;

	/** Ustawia Z punktu na terenie (trace w dół); fallback: wysokość centrum regionu. */
	void SnapToGround(FVector& Location, float FallbackZ) const;

	/** Spawnuje aktora i rejestruje go w regionie (streaming + ignorowanie w trace'ach). */
	AActor* SpawnGeneratedActor(UClass* Class, ELastNeonRegion Region, const FVector& Location, float Yaw);

	/** Konfiguruje DestructionComponent obiektu (zasób, ilość, cel zadań). */
	void ConfigureDestructible(AActor* Actor, EGeneratedKind Kind, const FString& ObjectId);

	/** ID obiektu: Region_Index_Typ, np. "Krakow_12_RuneStone". */
	static FString MakeObjectId(ELastNeonRegion Region, int32 SlotIndex, EGeneratedKind Kind);

	static const TCHAR* GetKindTag(EGeneratedKind Kind);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldGen", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> SceneRoot;

	/** Region -> aktorzy wygenerowani w regionie. */
	TMap<ELastNeonRegion, TArray<TWeakObjectPtr<AActor>>> ActiveRegionActors;

	/** Region -> pokolenie świata, dla którego region wygenerowano. */
	TMap<ELastNeonRegion, int32> ActiveRegionGenerations;

	TSet<ELastNeonRegion> ActiveRegions;

	/** Aktor -> ID obiektu (tylko obiekty zniszczalne). */
	TMap<TWeakObjectPtr<AActor>, FString> GeneratedActorIds;

	/** ID obiektów zniszczonych przez gracza — nie regenerują się. */
	TSet<FString> DestroyedIds;

	/** Aktorzy ignorowani przez trace do terenu (generator + wygenerowane obiekty). */
	TArray<AActor*> TraceIgnoreActors;

	FTimerHandle StreamingTimer;
};
