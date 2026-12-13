#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Camera/CameraShakeBase.h"
#include "LastNeonTypes.h"
#include "Seismic/SeismicTypes.h"
#include "SeismicSubsystem.generated.h"

class UNiagaraSystem;
class ATerrainCrackActor;
class ASurvivorRubbleActor;
class UNeonWorldSubsystem;
class UWorldMapSubsystem;
class UQBRAINSubsystem;
class USpatialProgramSubsystem;

/**
 * Podsystem sejsmiczny Last Neon — trzęsienia ziemi Meta Universum.
 *
 * ZASADY ADMINA MARCUSA:
 *  - Trzęsienia występują TYLKO w regionach sejsmicznych
 *    (FNeonRegionState::SeismicActivity > 0). Epicentrum zawsze leży
 *    w regionie sejsmicznym, a zniszczenia powstają wyłącznie w nim.
 *    Regiony bezpieczne (aktywność 0) są w pełni bezpieczne — domy
 *    gracza w nich nigdy nie dostają obrażeń strukturalnych.
 *  - Słabsze odczuwanie (drżenie kamery, panika stworzeń) może sięgać
 *    sąsiednich regionów, ale bez zniszczeń.
 *  - Domy gracza w regionach sejsmicznych niszczą się STOPNIOWO:
 *    ABuildingPieceActor::ApplySeismicStructuralDamage stosuje cap
 *    40% maksymalnej wytrzymałości na wstrząs i mnożnik wzmocnień
 *    antysejsmicznych; całkowite zawalenie tylko przy magnitudzie >= 8
 *    i słabej budowli. Ruiny świata zawalają się normalnie.
 *  - Silne trzęsienia (magnituda >= 6) są RZADKIE: niska bazowa szansa
 *    harmonogramu, magnituda >= 6 tylko przy aktywności >= 5 i maks.
 *    jeden silny wstrząs na region na 3 dni gry (cooldown per region).
 *    Słabsze wstrząsy (1-5) mogą być częstsze; poniżej magnitudy 4
 *    nie ma obrażeń strukturalnych — tylko drżenie i panika.
 *  - Sejsmika działa OD PIERWSZEGO DNIA świata, bez odblokowywania
 *    i bez okresu łaski: regiony sejsmiczne są aktywne od startu
 *    (Kraków 5, Warszawa 7, Gdańsk 3), pierwsza kontrola harmonogramu
 *    po 60 s od startu świata. Ewolucja NEON-a może z czasem
 *    przesuwać aktywność między regionami.
 *
 * NEON zapowiada każdy wstrząs (AnnounceEarthquake) i dostaje raport
 * do rdzenia. Echo ostrzega Marcusa. Po wstrząsach >= 5 gracze
 * w regionie sejsmicznym dostają zadanie ratunkowe, a gruzowiska
 * z ocalałymi czekają na ratunek albo plądrowanie.
 *
 * Podsystem działa autorytatywnie (serwer / gra lokalna); klienci
 * nie losują wstrząsów.
 */
UCLASS()
class LASTNEON_API USeismicSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// --- Klasy i efekty (domyślne ustawiane w Initialize) ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic|FX")
	TSubclassOf<UCameraShakeBase> ShakeClass;

	/** Opcjonalny pył Niagara przy epicentrum (przypisywany w Blueprint/konfiguracji). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic|FX")
	TObjectPtr<UNiagaraSystem> DustFX;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic")
	TSubclassOf<ATerrainCrackActor> TerrainCrackClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic")
	TSubclassOf<ASurvivorRubbleActor> SurvivorRubbleClass;

	// --- Harmonogram losowych wstrząsów ---
	/** Co ile sekund harmonogram sprawdza regiony sejsmiczne. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic|Schedule")
	float ScheduleCheckInterval = 30.0f;

	/** Pierwsza kontrola po starcie świata (sejsmika działa od pierwszego dnia). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic|Schedule")
	float FirstCheckDelay = 60.0f;

	/** Bazowa szansa wstrząsu na kontrolę: szansa = aktywność/10 * ta wartość. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic|Schedule")
	float BaseChancePerCheck = 0.004f;

	/** Od tej magnitudy wstrząs jest „silny" (szczeliny, cooldown, rzadkość). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic|Schedule")
	float StrongMagnitudeThreshold = 6.0f;

	/** Cooldown silnych wstrząsów per region, w dniach gry. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic|Schedule")
	int32 StrongQuakeCooldownDays = 3;

	/** Szansa, że losowanie o potencjale >= 6 faktycznie da silny wstrząs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic|Schedule")
	float StrongRollChance = 0.25f;

	// --- Przebieg wstrząsu ---
	/** Czas od zapowiedzi NEON-a do wstrząsu głównego (sekundy). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic")
	float WarningDuration = 3.0f;

	/** Współczynnik obrażeń strukturalnych: (magnituda-3)^2 * współczynnik * tłumienie. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic")
	float StructuralDamageCoefficient = 4.0f;

	/** Siła radialna na obiekty fizyczne na punkt magnitudy (delta prędkości). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic")
	float RadialForcePerMagnitude = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic")
	float AftershockMinDelay = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic")
	float AftershockMaxDelay = 600.0f;

	// --- Delegaty reakcji świata ---
	UPROPERTY(BlueprintAssignable, Category = "Seismic")
	FOnEarthquakeWarning OnEarthquakeWarning;

	UPROPERTY(BlueprintAssignable, Category = "Seismic")
	FOnEarthquakeStarted OnEarthquakeStarted;

	UPROPERTY(BlueprintAssignable, Category = "Seismic")
	FOnEarthquakeEnded OnEarthquakeEnded;

	/**
	 * Wywołuje trzęsienie ziemi w regionie sejsmicznym.
	 * Region bezpieczny jest odrzucany (log + false) — dotyczy to
	 * także wywołań admina. Epicenter = ZeroVector losuje punkt
	 * w regionie (WorldMapSubsystem; bez niego okolice gracza).
	 */
	UFUNCTION(BlueprintCallable, Category = "Seismic")
	bool TriggerEarthquake(ELastNeonRegion Region, float Magnitude, FVector Epicenter = FVector::ZeroVector, bool bAftershock = false, int32 ParentEventId = 0, bool bAdminForced = false);

	/**
	 * Moc admina Marcusa: wymusza wstrząs o danej magnitudzie.
	 * Pomija losowość i cooldown silnych wstrząsów, ale NIE pomija
	 * reguły stref sejsmicznych — region bezpieczny jest odrzucany
	 * z komunikatem NEON-a. Sprawdzenie uprawnień admina robi
	 * PlayerController przed wywołaniem.
	 */
	UFUNCTION(BlueprintCallable, Category = "Seismic")
	bool AdminTriggerEarthquake(ELastNeonRegion Region, float Magnitude);

	/** Intensywność odczuwana w punkcie: magnituda * tłumienie odległości. */
	UFUNCTION(BlueprintPure, Category = "Seismic")
	float GetFeltIntensityAt(FVector Location) const;

	/** Promień zniszczeń dla magnitudy (obrażenia tylko w regionie epicentrum). */
	UFUNCTION(BlueprintPure, Category = "Seismic")
	float GetDamageRadius(float Magnitude) const;

	/** Promień odczuwania dla magnitudy (drżenie sięga dalej niż zniszczenia). */
	UFUNCTION(BlueprintPure, Category = "Seismic")
	float GetFeelRadius(float Magnitude) const;

	/** Czy w regionie wolno teraz wywołać silny wstrząs (cooldown 3 dni gry). */
	UFUNCTION(BlueprintPure, Category = "Seismic")
	bool IsStrongQuakeAllowed(ELastNeonRegion Region) const;

	UFUNCTION(BlueprintPure, Category = "Seismic")
	bool IsEarthquakeActive() const { return !ActiveEvents.IsEmpty(); }

	UFUNCTION(BlueprintPure, Category = "Seismic")
	TArray<FSeismicEvent> GetActiveEvents() const { return ActiveEvents; }

private:
	/** Okresowa kontrola harmonogramu (tylko autorytet). */
	void ScheduleCheck();

	/** Losuje magnitudę z aktywności regionu, z bramką rzadkości silnych wstrząsów. */
	float RollScheduledMagnitude(int32 Activity, ELastNeonRegion Region);

	/** Faza ostrzeżenia: NEON zapowiada, Echo ostrzega, stworzenia uciekają. */
	void BeginWarningPhase(const FSeismicEvent& Event);

	UFUNCTION()
	void StartMainShock(int32 EventId);

	UFUNCTION()
	void EndEarthquake(int32 EventId);

	/** Planuje wstrząsy wtórne po wstrząsie głównym (30-60% szans, 1-3 sztuki). */
	void ScheduleAftershocks(const FSeismicEvent& MainEvent);

	UFUNCTION()
	void TriggerAftershock(ELastNeonRegion Region, float Magnitude, FVector Epicenter, int32 ParentEventId);

	/** Obrażenia strukturalne — wyłącznie w regionie epicentrum i promieniu zniszczeń. */
	void ApplyStructuralDamage(const FSeismicEvent& Event);

	/** Siła radialna na obiekty fizyczne w zasięgu wstrząsu. */
	void ApplyRadialForce(const FSeismicEvent& Event);

	/** Szczeliny terenu przy magnitudzie >= 6 (tylko region sejsmiczny). */
	void SpawnTerrainCracks(const FSeismicEvent& Event);

	/** Gruzowiska z ocalałymi przy magnitudzie >= 5 (tylko region sejsmiczny). */
	void SpawnSurvivorRubble(const FSeismicEvent& Event);

	/** Stworzenia i NPC uciekają od epicentrum na otwartą przestrzeń. */
	void PanicCreaturesAndNPCs(const FSeismicEvent& Event, bool bWarningPhase);

	/** Echo ostrzega Marcusa o nadchodzącym wstrząsie. */
	void WarnEcho(const FSeismicEvent& Event);

	/** Zadanie ratunkowe dla graczy w regionie sejsmicznym (magnituda >= 5). */
	void AssignRescueQuests(const FSeismicEvent& Event);

	void PlayEarthquakeShake(const FSeismicEvent& Event);
	void SpawnDustFX(const FSeismicEvent& Event);

	/** Epicentrum: zadane albo losowane w regionie (fallback: okolice gracza). */
	FVector ResolveEpicenter(ELastNeonRegion Region, const FVector& Requested);

	/** Punkt na gruncie pod zadaną pozycją (trace w dół). */
	FVector FindGroundLocation(const FVector& Point) const;

	/** Czy aktor leży w strefie zniszczeń: region epicentrum + promień zniszczeń. */
	bool IsActorInDamageZone(const AActor* Actor, const FSeismicEvent& Event) const;

	bool IsRegionActive(ELastNeonRegion Region) const;
	FSeismicEvent* FindEvent(int32 EventId);

	/** Reakcja na wydarzenie NEON-a: bSeismic = wstrząs w tym regionie. */
	UFUNCTION()
	void OnNeonWorldEvent(FNeonWorldEvent Event);

	UNeonWorldSubsystem* GetNeon() const;
	UWorldMapSubsystem* GetWorldMap() const;
	UQBRAINSubsystem* GetQBRAIN() const;
	USpatialProgramSubsystem* GetQPY() const;

	TArray<FSeismicEvent> ActiveEvents;
	int32 NextEventId = 1;

	/** Ostatni silny wstrząs per region (cooldown 3 dni gry, stan podsystemu). */
	TMap<ELastNeonRegion, FDateTime> LastStrongQuakeByRegion;

	FTimerHandle ScheduleTimer;
	TMap<int32, FTimerHandle> EventTimers;
	TArray<FTimerHandle> AftershockTimers;

	FRandomStream RandomStream;

	/** Tylko autorytet losuje i wykonuje wstrząsy (klient: false). */
	bool bAuthority = false;

	/** Blokada pętli: nasze AnnounceEarthquake też broadcastuje OnWorldEvent. */
	bool bAnnouncingOwnEarthquake = false;

	/** Czy udało się podpiąć pod OnWorldEvent NEON-a (ponawiane w ScheduleCheck). */
	bool bNeonBound = false;
};
