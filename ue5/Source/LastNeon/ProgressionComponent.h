#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LastNeonTypes.h"
#include "ProgressionComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnLevelUp, int32, NewLevel, int32, SkillPointsGranted);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnXPChanged, int64, CurrentXP, int64, XPForNextLevel);

/**
 * Rozwój postaci: XP, poziomy, punkty umiejętności (fizyczne/przetrwanie)
 * i punkty intelektu (myślenie/magia). Podwójna klasa po 60 poziomie;
 * admin Marcus ma hybrydę Runomanta-Łowca od poziomu 0.
 */
UCLASS(ClassGroup = (LastNeon), meta = (BlueprintSpawnableComponent))
class LASTNEON_API UProgressionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UProgressionComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Progression")
	int32 Level = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Progression")
	int64 XP = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Progression")
	int32 SkillPoints = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Progression")
	int32 IntellectPoints = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Progression")
	ELastNeonClass PrimaryClass = ELastNeonClass::Runomanta;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Progression")
	ELastNeonClass SecondaryClass = ELastNeonClass::None;

	/** Admin (Marcus): podwójna klasa dostępna od poziomu 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Progression")
	bool bAdminDualClass = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression")
	int32 DualClassUnlockLevel = 60;

	UPROPERTY(BlueprintAssignable, Category = "Progression")
	FOnLevelUp OnLevelUp;

	UPROPERTY(BlueprintAssignable, Category = "Progression")
	FOnXPChanged OnXPChanged;

	/** XP wymagane do przejścia z poziomu L na L+1. */
	UFUNCTION(BlueprintPure, Category = "Progression")
	int64 GetXPForNextLevel() const;

	UFUNCTION(BlueprintCallable, Category = "Progression")
	void AddXP(int64 Amount);

	UFUNCTION(BlueprintCallable, Category = "Progression")
	bool SpendSkillPoint();

	UFUNCTION(BlueprintCallable, Category = "Progression")
	bool SpendIntellectPoint();

	UFUNCTION(BlueprintPure, Category = "Progression")
	int32 GetTotalSkillPointsSpent() const { return TotalSkillPointsSpent; }

	UFUNCTION(BlueprintPure, Category = "Progression")
	int32 GetTotalIntellectPointsSpent() const { return TotalIntellectPointsSpent; }

	/** Odtwarza liczniki wydanych punktów po wczytaniu zapisu. */
	UFUNCTION(BlueprintCallable, Category = "Progression")
	void RestoreSpentPoints(int32 InSkillSpent, int32 InIntellectSpent)
	{
		TotalSkillPointsSpent = InSkillSpent;
		TotalIntellectPointsSpent = InIntellectSpent;
	}

	UFUNCTION(BlueprintPure, Category = "Progression")
	bool CanUnlockSecondClass() const;

	UFUNCTION(BlueprintCallable, Category = "Progression")
	bool UnlockSecondClass(ELastNeonClass NewClass);

	UFUNCTION(BlueprintCallable, Category = "Progression")
	void SetupAsAdminMarcus();

	/** Mnożnik obrażeń fizycznych z punktów umiejętności (prosta krzywa balansu). */
	UFUNCTION(BlueprintPure, Category = "Progression")
	float GetPhysicalPowerMultiplier() const;

	/** Mnożnik mocy magii z punktów intelektu. */
	UFUNCTION(BlueprintPure, Category = "Progression")
	float GetMagicPowerMultiplier() const;

private:
	UPROPERTY(SaveGame)
	int32 TotalSkillPointsSpent = 0;

	UPROPERTY(SaveGame)
	int32 TotalIntellectPointsSpent = 0;
};
