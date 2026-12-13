#pragma once

#include "CoreMinimal.h"
#include "LastNeonTypes.h"
#include "SeismicTypes.generated.h"

/**
 * Typy systemu sejsmicznego Last Neon.
 *
 * ZASADA ADMINA MARCUSA: trzęsienia ziemi NIE występują wszędzie —
 * tylko w regionach sejsmicznych (FNeonRegionState::SeismicActivity > 0).
 * Regiony z aktywnością 0 są bezpieczne sejsmicznie: domy gracza w nich
 * nigdy nie dostają obrażeń strukturalnych. Słabsze odczuwanie wstrząsu
 * (drżenie kamery, panika stworzeń) może sięgać poza region epicentrum,
 * ale ZNISZCZENIA powstają wyłącznie w regionie sejsmicznym wstrząsu.
 */

/** Faza pojedynczego wstrząsu: zapowiedź NEON-a, wstrząs główny, koniec. */
UENUM(BlueprintType)
enum class ESeismicPhase : uint8
{
	/** NEON zapowiedział wstrząs; Echo ostrzega, stworzenia uciekają. */
	Warning			UMETA(DisplayName = "Ostrzeżenie"),
	/** Wstrząs główny: drżenie kamery, obrażenia strukturalne, szczeliny. */
	MainShock		UMETA(DisplayName = "Wstrząs główny"),
	/** Faza wstrząsu wtórnego (po wstrząsie głównym, słabsza). */
	AftershockPhase	UMETA(DisplayName = "Wstrząs wtórny"),
	/** Wstrząs zakończony. */
	Ended			UMETA(DisplayName = "Zakończony")
};

/** Pojedyncze zdarzenie sejsmiczne (wstrząs główny albo wtórny). */
USTRUCT(BlueprintType)
struct FSeismicEvent
{
	GENERATED_BODY()

	/** Unikalne id wstrząsu w obrębie sesji świata. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic")
	int32 Id = 0;

	/** Region epicentrum — zawsze region sejsmiczny. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic")
	ELastNeonRegion Region = ELastNeonRegion::BielskoBiala;

	/** Epicentrum wstrząsu (środek zniszczeń i drżenia). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic")
	FVector Epicenter = FVector::ZeroVector;

	/** Magnituda 1-9 (skala gry). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic")
	float Magnitude = 1.0f;

	/** Moment zapowiedzi wstrząsu (prawdziwy zegar — czwarty wymiar). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic")
	FDateTime StartTime;

	/** Czas trwania wstrząsu głównego w sekundach (okno drżenia). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic")
	float Duration = 6.0f;

	/** Czy to wstrząs wtórny po silniejszym wstrząsie głównym. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic")
	bool bAftershock = false;

	/** Id wstrząsu głównego dla wstrząsów wtórnych (0 = brak). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic")
	int32 ParentId = 0;

	/** Czy wstrząs wywołał admin (Marcus) — pomija losowość harmonogramu. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic")
	bool bAdminForced = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seismic")
	ESeismicPhase Phase = ESeismicPhase::Warning;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEarthquakeWarning, FSeismicEvent, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEarthquakeStarted, FSeismicEvent, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEarthquakeEnded, FSeismicEvent, Event);
