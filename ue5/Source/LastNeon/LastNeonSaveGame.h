#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "LastNeonTypes.h"
#include "QuestTypes.h"
#include "CraftingTypes.h"
#include "LastNeonSaveGame.generated.h"

/** Zapis postępu konta gracza (jeden slot na konto: "LastNeon_<username>"). */
UCLASS()
class LASTNEON_API ULastNeonSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Save")
	FString Username;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Save")
	int32 Level = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Save")
	int64 XP = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Save")
	int32 SkillPoints = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Save")
	int32 IntellectPoints = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Save")
	int32 SkillPointsSpent = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Save")
	int32 IntellectPointsSpent = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Save")
	ELastNeonClass PrimaryClass = ELastNeonClass::Runomanta;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Save")
	ELastNeonClass SecondaryClass = ELastNeonClass::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Save")
	float MoralityScore = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Save")
	TMap<ELastNeonResource, int32> Resources;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Save")
	TArray<FLastNeonQuestState> Quests;

	/** Pełny postęp zadań (cele z licznikami) — źródło prawdy QuestComponent. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Save")
	TArray<FQuestProgress> QuestProgress;

	/** Artefakty gracza z craftingu (typ + poziom ulepszenia). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Save")
	TArray<FOwnedArtifact> Artifacts;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Save")
	ELastNeonRegion CurrentRegion = ELastNeonRegion::BielskoBiala;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Save")
	FVector PlayerLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Save")
	FDateTime SavedAt;

	static FString GetSlotNameForUser(const FString& InUsername);
	static bool SaveProgressForUser(const FString& InUsername, ULastNeonSaveGame* SaveData);
	static ULastNeonSaveGame* LoadProgressForUser(const FString& InUsername);
};

/** Magazyn kont lokalnych bety (slot "LastNeonAccounts"). */
UCLASS()
class LASTNEON_API ULastNeonAccountStore : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Accounts")
	TArray<FPlayerAccount> Accounts;
};
