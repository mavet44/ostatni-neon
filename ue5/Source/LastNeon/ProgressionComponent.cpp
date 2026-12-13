#include "ProgressionComponent.h"

UProgressionComponent::UProgressionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

int64 UProgressionComponent::GetXPForNextLevel() const
{
	// Krzywa: 100 * L^1.6 — szybki start, długi grind po 60 poziomie.
	return static_cast<int64>(100.0 * FMath::Pow(static_cast<float>(Level), 1.6f));
}

void UProgressionComponent::AddXP(int64 Amount)
{
	if (Amount <= 0)
	{
		return;
	}

	XP += Amount;

	while (XP >= GetXPForNextLevel())
	{
		XP -= GetXPForNextLevel();
		Level++;

		// Co poziom: 1 punkt umiejętności i 1 punkt intelektu.
		SkillPoints += 1;
		IntellectPoints += 1;

		OnLevelUp.Broadcast(Level, 1);
	}

	OnXPChanged.Broadcast(XP, GetXPForNextLevel());
}

bool UProgressionComponent::SpendSkillPoint()
{
	if (SkillPoints <= 0)
	{
		return false;
	}
	SkillPoints--;
	TotalSkillPointsSpent++;
	return true;
}

bool UProgressionComponent::SpendIntellectPoint()
{
	if (IntellectPoints <= 0)
	{
		return false;
	}
	IntellectPoints--;
	TotalIntellectPointsSpent++;
	return true;
}

bool UProgressionComponent::CanUnlockSecondClass() const
{
	if (SecondaryClass != ELastNeonClass::None)
	{
		return false;
	}
	return bAdminDualClass || Level >= DualClassUnlockLevel;
}

bool UProgressionComponent::UnlockSecondClass(ELastNeonClass NewClass)
{
	if (!CanUnlockSecondClass() || NewClass == ELastNeonClass::None || NewClass == PrimaryClass)
	{
		return false;
	}
	SecondaryClass = NewClass;
	return true;
}

void UProgressionComponent::SetupAsAdminMarcus()
{
	bAdminDualClass = true;
	PrimaryClass = ELastNeonClass::Runomanta;
	SecondaryClass = ELastNeonClass::Lowca;
	// Admin startuje z zapasem punktów intelektu Runomanty.
	IntellectPoints += 2;
}

float UProgressionComponent::GetPhysicalPowerMultiplier() const
{
	return 1.0f + 0.04f * static_cast<float>(TotalSkillPointsSpent);
}

float UProgressionComponent::GetMagicPowerMultiplier() const
{
	float Multiplier = 1.0f + 0.05f * static_cast<float>(TotalIntellectPointsSpent);
	if (PrimaryClass == ELastNeonClass::Runomanta || SecondaryClass == ELastNeonClass::Runomanta)
	{
		Multiplier += 0.15f;
	}
	return Multiplier;
}
