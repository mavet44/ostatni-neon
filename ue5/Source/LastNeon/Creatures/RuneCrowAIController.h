#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "RuneCrowAIController.generated.h"

class ARuneCrowCharacter;

/** Stany zachowania kruka runicznego. */
UENUM(BlueprintType)
enum class ECrowState : uint8
{
	Circle	UMETA(DisplayName = "Krąży nad regionem"),
	Observe	UMETA(DisplayName = "Obserwuje gracza"),
	Steal	UMETA(DisplayName = "Kradnie żywność"),
	Perch	UMETA(DisplayName = "Odpoczywa na ruinach"),
	Flee	UMETA(DisplayName = "Ucieka")
};

/**
 * AI kruka runicznego: inteligentny obserwator ruin.
 *
 * Krąży nad regionem, gdy zauważy gracza — obserwuje go z dystansu,
 * alarmuje wilki w pobliżu (AlertToPlayer) i czasem nurkuje, by ukraść
 * żywność. Odpoczywa na ruinach z tagiem „Perch". Ucieka, gdy gracz
 * podejdzie za blisko albo kruk oberwie.
 *
 * Lot sterowany jest ręcznie w Tick (AddMovementInput w trybie Flying),
 * bo navmesh jest naziemny i nie nadaje się do lotu. Decyzje co 0.25 s.
 */
UCLASS()
class LASTNEON_API ARuneCrowAIController : public AAIController
{
	GENERATED_BODY()

public:
	ARuneCrowAIController();

	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void Tick(float DeltaTime) override;

	UPROPERTY(BlueprintReadOnly, Category = "CrowAI")
	ECrowState CurrentState = ECrowState::Circle;

	/** Promień krążenia nad środkiem regionu (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrowAI")
	float CircleRadius = 1400.0f;

	/** Wysokość krążenia nad środkiem regionu (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrowAI")
	float CircleHeight = 700.0f;

	/** Dystans, z którego kruk zauważa gracza (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrowAI")
	float ObserveRadius = 2600.0f;

	/** Dystans obserwacji gracza (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrowAI")
	float ObserveDistance = 900.0f;

	/** Promień alarmowania wilków wokół kruka (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrowAI")
	float AlertRadius = 2800.0f;

	/** Dystans gracza od wilka, przy którym alarm ma sens (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrowAI")
	float AlertPlayerDistance = 1800.0f;

	/** Dystans, z którego kruk może ukraść żywność (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrowAI")
	float StealRadius = 170.0f;

	/** Szansa próby kradzieży przy każdej decyzji obserwacji (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrowAI")
	float StealChance = 0.12f;

	/** Minimalny odstęp między próbami kradzieży (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrowAI")
	float StealCooldown = 25.0f;

	/** Gracz bliżej niż ten dystans = ucieczka (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrowAI")
	float FleeRadius = 260.0f;

	/** Czas odpoczynku na ruinach (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CrowAI")
	float PerchRestTime = 12.0f;

private:
	void DecisionTick();
	void SetState(ECrowState NewState);
	void SteerToward(FVector Target, float DeltaTime);
	void AlertWolves(AActor* Player);
	void TrySteal(AActor* Player);
	AActor* FindNearestPerch() const;

	TWeakObjectPtr<ARuneCrowCharacter> Crow;
	FVector RegionCenter = FVector::ZeroVector;
	FVector CurrentTarget = FVector::ZeroVector;
	float CircleAngle = 0.0f;
	float ObserveAngle = 0.0f;
	float StateEndTime = 0.0f;
	float LastStealTime = -100.0f;
	float LastAlertTime = -100.0f;
	float LastKnownHealth = 1.0f;
	bool bPerched = false;
	TWeakObjectPtr<AActor> CurrentPerch;

	FTimerHandle DecisionTimer;
};
