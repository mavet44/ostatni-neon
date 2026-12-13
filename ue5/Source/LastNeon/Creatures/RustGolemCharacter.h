#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "LastNeonTypes.h"
#include "RustGolemCharacter.generated.h"

class USurvivalComponent;
class ARustGolemCharacter;
class UCameraShakeBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGolemSlam, ARustGolemCharacter*, Golem);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnGolemDied, ARustGolemCharacter*, Golem, AActor*, Killer);

/**
 * Rdzawy golem — powolny, terytorialny strażnik ruin.
 *
 * Dużo zdrowia, silny atak obszarowy (slam), odporność na neon
 * (nie ucieka przed światłem jak wilki). Cecha gatunku „wytrzymałość"
 * chroni go przed obrażeniami od zimna, ale zimą porusza się wolniej
 * (temperatura z UWeatherSubsystem).
 *
 * Zdrowie trzyma USurvivalComponent (atak gracza już w niego trafia).
 * Mesh i animacje przypisuje się w Blueprint. Zachowaniem steruje
 * ARustGolemAIController.
 */
UCLASS()
class LASTNEON_API ARustGolemCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ARustGolemCharacter();

	virtual void BeginPlay() override;

	/** Obrażenia silnikowe trafiają do SurvivalComponent; zapamiętujemy napastnika. */
	virtual float TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Golem")
	TObjectPtr<USurvivalComponent> SurvivalComponent;

	/** Region golema — do temperatury z podsystemu pogody (spowolnienie zimą). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Golem")
	ELastNeonRegion Region = ELastNeonRegion::BielskoBiala;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Golem")
	float MaxHealth = 800.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Golem")
	float BaseSpeed = 180.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Golem|Combat")
	float SlamDamage = 35.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Golem|Combat")
	float SlamRadius = 320.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Golem|Combat")
	float SlamCooldown = 3.0f;

	/** Opcjonalny wstrząs kamery przy slamie (asset Blueprint); bez niego tylko obrażenia. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Golem|Combat")
	TSubclassOf<UCameraShakeBase> SlamCameraShake;

	/** Cecha „wytrzymałość": 1.0 = pełna odporność na obrażenia od zimna. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Golem")
	float ColdResistance = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Golem|Reward")
	int64 XPReward = 120;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Golem|Reward")
	int32 ScrapReward = 5;

	UPROPERTY(BlueprintAssignable, Category = "Golem")
	FOnGolemSlam OnGolemSlam;

	UPROPERTY(BlueprintAssignable, Category = "Golem")
	FOnGolemDied OnGolemDied;

	/**
	 * Atak obszarowy: obrażenia wszystkim postaciom z SurvivalComponent
	 * w promieniu (poza samym golemem) + delegat + opcjonalny wstrząs kamery.
	 * Zwraca true, jeśli slam się wykonał (cooldown pozwala).
	 */
	UFUNCTION(BlueprintCallable, Category = "Golem")
	bool PerformSlam();

	UFUNCTION(BlueprintPure, Category = "Golem")
	bool IsDead() const { return bIsDead; }

	UFUNCTION(BlueprintPure, Category = "Golem")
	float GetHealthPercent() const;

	/** Punkt spawnu = środek terytorium (ustawiany w BeginPlay). */
	UFUNCTION(BlueprintPure, Category = "Golem")
	FVector GetTerritoryCenter() const { return TerritoryCenter; }

private:
	UFUNCTION()
	void HandleDeath();

	void RewardKiller(AActor* Killer);

	bool bIsDead = false;
	float LastSlamTime = -100.0f;
	FVector TerritoryCenter = FVector::ZeroVector;
	TWeakObjectPtr<AActor> LastAttacker;
};
