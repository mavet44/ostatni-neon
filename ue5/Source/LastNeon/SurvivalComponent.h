#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SurvivalComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSurvivalStatChanged, float, NewValue);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPlayerDied);

/**
 * Statystyki przetrwania: zdrowie, głód, energia, mana.
 * Multiplayer: statystyki replikują się z serwera (autorytet) do klientów;
 * mutacje wykonuje tylko autorytet (w single-playerze autorytet jest zawsze).
 * Klienci odświeżają UI przez OnRep i delegaty OnHealthChanged/OnDied.
 */
UCLASS(ClassGroup = (LastNeon), meta = (BlueprintSpawnableComponent))
class LASTNEON_API USurvivalComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USurvivalComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Replicated, Category = "Survival")
	float MaxHealth = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, ReplicatedUsing = OnRep_Health, Category = "Survival")
	float Health = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Replicated, Category = "Survival")
	float MaxHunger = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Replicated, Category = "Survival")
	float Hunger = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Replicated, Category = "Survival")
	float MaxEnergy = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Replicated, Category = "Survival")
	float Energy = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Replicated, Category = "Survival")
	float MaxMana = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Replicated, Category = "Survival")
	float Mana = 100.0f;

	/** Tempo utraty głodu na sekundę. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Survival")
	float HungerDecayPerSecond = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Survival")
	float EnergyRegenPerSecond = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Survival")
	float ManaRegenPerSecond = 1.8f;

	/** Dodatkowa regeneracja many (np. aura Echo Technomanty). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Survival")
	float BonusManaRegen = 0.0f;

	UPROPERTY(BlueprintAssignable, Category = "Survival")
	FOnSurvivalStatChanged OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "Survival")
	FOnPlayerDied OnDied;

	UFUNCTION(BlueprintCallable, Category = "Survival")
	void ApplyDamage(float Amount);

	UFUNCTION(BlueprintCallable, Category = "Survival")
	void Heal(float Amount);

	UFUNCTION(BlueprintCallable, Category = "Survival")
	void Eat(float Nutrition);

	UFUNCTION(BlueprintCallable, Category = "Survival")
	bool SpendEnergy(float Amount);

	UFUNCTION(BlueprintCallable, Category = "Survival")
	bool SpendMana(float Amount);

	UFUNCTION(BlueprintCallable, Category = "Survival")
	void RestoreAll();

	UFUNCTION(BlueprintPure, Category = "Survival")
	bool IsAlive() const { return Health > 0.0f; }

	UFUNCTION(BlueprintPure, Category = "Survival")
	float GetHealthPercent() const { return MaxHealth > 0.0f ? Health / MaxHealth : 0.0f; }

	UFUNCTION(BlueprintPure, Category = "Survival")
	float GetHungerPercent() const { return MaxHunger > 0.0f ? Hunger / MaxHunger : 0.0f; }

	UFUNCTION(BlueprintPure, Category = "Survival")
	float GetEnergyPercent() const { return MaxEnergy > 0.0f ? Energy / MaxEnergy : 0.0f; }

	UFUNCTION(BlueprintPure, Category = "Survival")
	float GetManaPercent() const { return MaxMana > 0.0f ? Mana / MaxMana : 0.0f; }

protected:
	/** Klient: zdrowie przyszło z serwera — odśwież UI i wykryj śmierć/odrodzenie. */
	UFUNCTION()
	void OnRep_Health();

private:
	/** Czy ten komponent ma autorytet sieciowy (serwer lub single-player). */
	bool HasAuthority() const;

	bool bDeathBroadcast = false;
};
