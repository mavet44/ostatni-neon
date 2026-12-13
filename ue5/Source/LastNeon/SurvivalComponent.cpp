#include "SurvivalComponent.h"

USurvivalComponent::USurvivalComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.25f;
}

void USurvivalComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!IsAlive())
	{
		return;
	}

	Hunger = FMath::Clamp(Hunger - HungerDecayPerSecond * DeltaTime, 0.0f, MaxHunger);

	if (Hunger <= 0.0f)
	{
		ApplyDamage(0.6f * DeltaTime);
	}
	else
	{
		Energy = FMath::Clamp(Energy + EnergyRegenPerSecond * DeltaTime, 0.0f, MaxEnergy);
	}

	Mana = FMath::Clamp(Mana + (ManaRegenPerSecond + BonusManaRegen) * DeltaTime, 0.0f, MaxMana);
}

void USurvivalComponent::ApplyDamage(float Amount)
{
	if (Amount <= 0.0f || !IsAlive())
	{
		return;
	}

	Health = FMath::Clamp(Health - Amount, 0.0f, MaxHealth);
	OnHealthChanged.Broadcast(Health);

	if (!IsAlive() && !bDeathBroadcast)
	{
		bDeathBroadcast = true;
		OnDied.Broadcast();
	}
}

void USurvivalComponent::Heal(float Amount)
{
	if (Amount <= 0.0f)
	{
		return;
	}

	Health = FMath::Clamp(Health + Amount, 0.0f, MaxHealth);
	if (Health > 0.0f)
	{
		bDeathBroadcast = false;
	}
	OnHealthChanged.Broadcast(Health);
}

void USurvivalComponent::Eat(float Nutrition)
{
	Hunger = FMath::Clamp(Hunger + Nutrition, 0.0f, MaxHunger);
}

bool USurvivalComponent::SpendEnergy(float Amount)
{
	if (Energy < Amount)
	{
		return false;
	}
	Energy -= Amount;
	return true;
}

bool USurvivalComponent::SpendMana(float Amount)
{
	if (Mana < Amount)
	{
		return false;
	}
	Mana -= Amount;
	return true;
}

void USurvivalComponent::RestoreAll()
{
	Health = MaxHealth;
	Hunger = MaxHunger;
	Energy = MaxEnergy;
	Mana = MaxMana;
	bDeathBroadcast = false;
	OnHealthChanged.Broadcast(Health);
}
