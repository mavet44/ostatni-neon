#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "RustGolemAIController.generated.h"

class ARustGolemCharacter;

/** Stany zachowania rdzawego golema. */
UENUM(BlueprintType)
enum class EGolemState : uint8
{
	Idle		UMETA(DisplayName = "Czuwanie"),
	Chase		UMETA(DisplayName = "Pościg"),
	Slam		UMETA(DisplayName = "Uderzenie obszarowe"),
	ReturnHome	UMETA(DisplayName = "Powrót na terytorium")
};

/**
 * AI rdzawego golema: terytorialny strażnik ruin.
 *
 * Atakuje tylko, gdy gracz wejdzie na jego terytorium (promień od punktu
 * spawnu); poza nim wraca do czuwania. Nie ucieka przed neonem ani ogniem.
 * Zimą (temperatura < 0°C z UWeatherSubsystem) porusza się o 30% wolniej —
 * cecha „wytrzymałość" chroni go przed obrażeniami od zimna, nie przed
 * sztywnością zardzewiałych stawów.
 *
 * Decyzje co 0.25 s (timer), ruch przez MoveToLocation/MoveToActor.
 * WYMAGA NavMeshBoundsVolume na poziomie.
 */
UCLASS()
class LASTNEON_API ARustGolemAIController : public AAIController
{
	GENERATED_BODY()

public:
	ARustGolemAIController();

	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	UPROPERTY(BlueprintReadOnly, Category = "GolemAI")
	EGolemState CurrentState = EGolemState::Idle;

	/** Promień terytorium od punktu spawnu (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GolemAI")
	float TerritoryRadius = 1200.0f;

	/** Promień wykrywania gracza na terytorium (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GolemAI")
	float SightRadius = 1500.0f;

	/** Dystans, z którego golem wykonuje slam (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GolemAI")
	float SlamRange = 280.0f;

	/** Mnożnik prędkości zimą (temperatura poniżej 0°C). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GolemAI")
	float WinterSpeedMultiplier = 0.7f;

	/** Czas bezruchu po slamie (animacja uderzenia). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GolemAI")
	float SlamRecoveryTime = 1.0f;

private:
	void DecisionTick();
	void SetState(EGolemState NewState);
	bool CanPerceivePlayer(AActor* Player) const;
	void UpdateSpeedFromWeather();

	TWeakObjectPtr<ARustGolemCharacter> Golem;
	float SlamEndTime = 0.0f;

	FTimerHandle DecisionTimer;
};
