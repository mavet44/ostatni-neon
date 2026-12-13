#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "NeonWolfCharacter.generated.h"

class USurvivalComponent;
class UPointLightComponent;
class ANeonWolfCharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnWolfDied, ANeonWolfCharacter*, Wolf, AActor*, Killer);

/**
 * Neonowy wilk — nocny łowca Meta Universum.
 *
 * Zdrowie trzyma USurvivalComponent (atak i zaklęcie gracza już trafiają
 * w ten komponent), a śmierć obsługuje delegat OnDied. Mesh i szkielet
 * przypisuje się w Blueprint — komponent mesh dziedziczony z ACharacter
 * wystarczy. Poświata oczu to opcjonalny PointLight.
 *
 * Zachowaniem steruje ANeonWolfAIController (stado, agresja, ucieczka
 * przed ogniem). Wilk może zostać zaalarmowany przez kruka runicznego
 * (AlertToPlayer).
 */
UCLASS()
class LASTNEON_API ANeonWolfCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ANeonWolfCharacter();

	virtual void BeginPlay() override;

	/** Obrażenia silnikowe (TakeDamage) trafiają do SurvivalComponent; zapamiętujemy napastnika. */
	virtual float TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wolf")
	TObjectPtr<USurvivalComponent> SurvivalComponent;

	/** Neonowa poświata oczu (opcjonalna; wyłączalna w Blueprint). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wolf")
	TObjectPtr<UPointLightComponent> EyeGlowLight;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wolf")
	float MaxHealth = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wolf")
	float MeleeDamage = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wolf")
	float WalkSpeed = 320.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wolf")
	float SprintSpeed = 650.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wolf|Reward")
	int64 XPReward = 40;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wolf|Reward")
	int32 FoodReward = 2;

	/** Szansa 0..1 na dodatkowy odłamek neonu po zabójstwie. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wolf|Reward")
	float NeonShardChance = 0.5f;

	UPROPERTY(BlueprintAssignable, Category = "Wolf")
	FOnWolfDied OnWolfDied;

	/**
	 * Alarm od kruka runicznego: wilk rusza w stronę gracza.
	 * Kontroler czyta ten stan i sam go czyści po upływie czasu.
	 */
	UFUNCTION(BlueprintCallable, Category = "Wolf")
	void AlertToPlayer(FVector PlayerLocation);

	UFUNCTION(BlueprintPure, Category = "Wolf")
	bool IsDead() const { return bIsDead; }

	UFUNCTION(BlueprintPure, Category = "Wolf")
	float GetHealthPercent() const;

	/** Czy wilk jest aktualnie zaalarmowany (kruk / ostatni atak). */
	UPROPERTY(BlueprintReadOnly, Category = "Wolf")
	bool bAlerted = false;

	UPROPERTY(BlueprintReadOnly, Category = "Wolf")
	FVector AlertLocation = FVector::ZeroVector;

	/** Czas świata, do którego obowiązuje alarm. */
	UPROPERTY(BlueprintReadOnly, Category = "Wolf")
	float AlertEndTime = 0.0f;

private:
	UFUNCTION()
	void HandleDeath();

	void RewardKiller(AActor* Killer);

	bool bIsDead = false;
	TWeakObjectPtr<AActor> LastAttacker;
};
