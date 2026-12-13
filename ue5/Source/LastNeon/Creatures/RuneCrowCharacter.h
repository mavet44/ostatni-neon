#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "RuneCrowCharacter.generated.h"

class USurvivalComponent;
class ARuneCrowCharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnFoodStolen, ARuneCrowCharacter*, Crow, AActor*, Victim);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCrowDied, ARuneCrowCharacter*, Crow, AActor*, Killer);

/**
 * Kruk runiczny — inteligentny, latający obserwator ruin.
 *
 * Krąży nad regionem, obserwuje gracza, alarmuje wilki i czasem kradnie
 * żywność. Odpoczywa na ruinach (aktorzy z tagiem „Perch").
 * Zachowaniem steruje ARuneCrowAIController (stany Circle/Observe/Steal/Perch/Flee).
 *
 * Lata w trybie Flying komponentu ruchu postaci; mesh i animacje
 * przypisuje się w Blueprint. Zdrowie trzyma USurvivalComponent
 * (atak gracza już w niego trafia).
 */
UCLASS()
class LASTNEON_API ARuneCrowCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ARuneCrowCharacter();

	virtual void BeginPlay() override;

	/** Obrażenia silnikowe trafiają do SurvivalComponent; zapamiętujemy napastnika. */
	virtual float TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Crow")
	TObjectPtr<USurvivalComponent> SurvivalComponent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crow")
	float MaxHealth = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crow")
	float FlySpeed = 700.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crow|Reward")
	int64 XPReward = 15;

	UPROPERTY(BlueprintAssignable, Category = "Crow")
	FOnFoodStolen OnFoodStolen;

	UPROPERTY(BlueprintAssignable, Category = "Crow")
	FOnCrowDied OnCrowDied;

	/**
	 * Powiadomienie o udanej kradzieży: delegat + komunikat NEON-a do gracza.
	 * Wywołuje kontroler po udanym ConsumeResource żywności.
	 */
	UFUNCTION(BlueprintCallable, Category = "Crow")
	void NotifyFoodStolen(AActor* Victim);

	UFUNCTION(BlueprintPure, Category = "Crow")
	bool IsDead() const { return bIsDead; }

	UFUNCTION(BlueprintPure, Category = "Crow")
	float GetHealthPercent() const;

private:
	UFUNCTION()
	void HandleDeath();

	void RewardKiller(AActor* Killer);

	bool bIsDead = false;
	TWeakObjectPtr<AActor> LastAttacker;
};
