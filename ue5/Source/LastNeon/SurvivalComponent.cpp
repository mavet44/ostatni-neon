#include "SurvivalComponent.h"
#include "Net/UnrealNetwork.h"

USurvivalComponent::USurvivalComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.25f;

	// Multiplayer: statystyki replikują się do klientów (UI, paski nad głowami).
	SetIsReplicatedByDefault(true);
}

bool USurvivalComponent::HasAuthority() const
{
	// W single-playerze właściciel zawsze ma autorytet; na kliencie sieciowym nigdy.
	const AActor* Owner = GetOwner();
	return !Owner || Owner->HasAuthority();
}

void USurvivalComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(USurvivalComponent, Health);
	DOREPLIFETIME(USurvivalComponent, MaxHealth);
	DOREPLIFETIME(USurvivalComponent, Hunger);
	DOREPLIFETIME(USurvivalComponent, MaxHunger);
	DOREPLIFETIME(USurvivalComponent, Energy);
	DOREPLIFETIME(USurvivalComponent, MaxEnergy);
	DOREPLIFETIME(USurvivalComponent, Mana);
	DOREPLIFETIME(USurvivalComponent, MaxMana);
}

void USurvivalComponent::OnRep_Health()
{
	// Klient: serwer zmienił zdrowie — UI słucha tego samego delegatu co w single-playerze.
	OnHealthChanged.Broadcast(Health);

	if (!IsAlive() && !bDeathBroadcast)
	{
		bDeathBroadcast = true;
		OnDied.Broadcast();
	}
	else if (IsAlive())
	{
		bDeathBroadcast = false;
	}
}

void USurvivalComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Głód i regeneracja liczone tylko na autorytecie; klient dostaje wyniki replikacją.
	if (!HasAuthority() || !IsAlive())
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
	if (!HasAuthority() || Amount <= 0.0f || !IsAlive())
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
	if (!HasAuthority() || Amount <= 0.0f)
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
	if (!HasAuthority())
	{
		return;
	}

	Hunger = FMath::Clamp(Hunger + Nutrition, 0.0f, MaxHunger);
}

bool USurvivalComponent::SpendEnergy(float Amount)
{
	if (!HasAuthority())
	{
		// Klient: tylko sprawdzenie dostępności (predykcja sprintu), bez mutacji.
		// Prawdziwy wydatek zatwierdza serwer (Server RPC akcji — kolejny etap).
		return Energy >= Amount;
	}

	if (Energy < Amount)
	{
		return false;
	}
	Energy -= Amount;
	return true;
}

bool USurvivalComponent::SpendMana(float Amount)
{
	if (!HasAuthority())
	{
		// Klient: tylko sprawdzenie dostępności (predykcja czaru), bez mutacji.
		return Mana >= Amount;
	}

	if (Mana < Amount)
	{
		return false;
	}
	Mana -= Amount;
	return true;
}

void USurvivalComponent::RestoreAll()
{
	if (!HasAuthority())
	{
		return;
	}

	Health = MaxHealth;
	Hunger = MaxHunger;
	Energy = MaxEnergy;
	Mana = MaxMana;
	bDeathBroadcast = false;
	OnHealthChanged.Broadcast(Health);
}
