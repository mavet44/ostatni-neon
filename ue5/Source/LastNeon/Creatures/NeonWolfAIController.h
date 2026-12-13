#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "NeonWolfAIController.generated.h"

class ANeonWolfCharacter;

/** Stany zachowania neonowego wilka. */
UENUM(BlueprintType)
enum class EWolfState : uint8
{
	Idle	UMETA(DisplayName = "Spoczynek"),
	Wander	UMETA(DisplayName = "Wędrówka"),
	Stalk	UMETA(DisplayName = "Skradanie"),
	Attack	UMETA(DisplayName = "Atak"),
	Flee	UMETA(DisplayName = "Ucieczka"),
	Regroup	UMETA(DisplayName = "Zbiórka stada")
};

/**
 * AI neonowego wilka: stado z liderem, agresja zależna od losu gracza,
 * pory doby i pogody, ucieczka przed ogniem i silnym neonem.
 *
 * Decyzje zapadają co 0.25 s (timer), ruch przez MoveToLocation/MoveToActor.
 * WYMAGA NavMeshBoundsVolume na poziomie — bez navmesha wilk nie znajdzie drogi.
 *
 * Agresja efektywna = BaseAggression * FateComponent gracza
 * (GetCreatureAggressionMultiplier) * mnożnik nocy (1.5) * mnożnik pogody
 * (UWeatherSubsystem::GetCreatureActivityMultiplier — burza neonowa 1.4).
 * Agresja skaluje promień wykrywania i decyduje o ataku vs skradaniu.
 */
UCLASS()
class LASTNEON_API ANeonWolfAIController : public AAIController
{
	GENERATED_BODY()

public:
	ANeonWolfAIController();

	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	UPROPERTY(BlueprintReadOnly, Category = "WolfAI")
	EWolfState CurrentState = EWolfState::Idle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WolfAI")
	float BaseAggression = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WolfAI")
	float SightRadius = 1600.0f;

	/** Agresja efektywna powyżej tego progu = atak zamiast skradania. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WolfAI")
	float AttackAggressionThreshold = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WolfAI")
	float AttackRange = 160.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WolfAI")
	float AttackCooldown = 1.4f;

	/** Dystans, z którego wilk obserwuje gracza w stanie Stalk. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WolfAI")
	float StalkDistance = 550.0f;

	/** Promień, w którym wilk szuka stada. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WolfAI")
	float PackRadius = 3000.0f;

	/** Dystans od lidera, po którego przekroczeniu wilk wraca do stada. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WolfAI")
	float RegroupDistance = 900.0f;

	/** Promień ucieczki przed ogniem (tag „Fire") i silnym neonem (tag „NeonLight"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WolfAI")
	float FleeRadius = 700.0f;

	/** Udział zdrowia, poniżej którego wilk ucieka od gracza. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WolfAI")
	float FleeHealthPercent = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WolfAI")
	float WanderRadius = 1200.0f;

private:
	void DecisionTick();
	void SetState(EWolfState NewState);

	/** Lider stada: żywy wilk o najwyższym zdrowiu w promieniu stada (remis: najniższy ID). */
	ANeonWolfCharacter* FindPackLeader() const;

	/** Agresja efektywna wobec konkretnego gracza. */
	float ComputeAggression(AActor* Player) const;

	/** Percepcja: dystans + linia wzroku (trace ECC_Visibility). */
	bool CanPerceivePlayer(AActor* Player, float EffectiveSightRadius) const;

	/** Najbliższe źródło strachu (ogień/neon) w promieniu ucieczki; nullptr = brak. */
	AActor* FindFearSource() const;

	void FleeFrom(FVector ThreatLocation);
	void PickWanderTarget();
	bool TryGetQPYMigrationTarget(FVector& OutTarget) const;
	void TryBite(AActor* Player);
	void ApplyStateSpeed();

	TWeakObjectPtr<ANeonWolfCharacter> Wolf;
	FVector HomeLocation = FVector::ZeroVector;
	FVector WanderTarget = FVector::ZeroVector;
	bool bHasWanderTarget = false;
	float IdleEndTime = 0.0f;
	float LastBiteTime = -100.0f;

	FTimerHandle DecisionTimer;
};
