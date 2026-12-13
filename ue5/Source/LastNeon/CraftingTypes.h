#pragma once

#include "CoreMinimal.h"
#include "LastNeonTypes.h"
#include "CraftingTypes.generated.h"

/** Typy craftingu artefaktów Last Neon (neon + runy). */

/** Artefakty wytwarzane przez gracza. */
UENUM(BlueprintType)
enum class EArtifactType : uint8
{
	None		UMETA(DisplayName = "Brak"),
	NeonBlade	UMETA(DisplayName = "Neonowe ostrze"),
	RuneShield	UMETA(DisplayName = "Runiczna tarcza"),
	LightCharm	UMETA(DisplayName = "Amulet światła"),
	SurvivalKit	UMETA(DisplayName = "Zestaw przetrwania"),
	NeonLantern	UMETA(DisplayName = "Neonowa latarnia"),
	RuneAmulet	UMETA(DisplayName = "Runiczny amulet")
};

/** Receptura craftingu: składniki, wymagania punktów, wynik. */
USTRUCT(BlueprintType)
struct FCraftingRecipe
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Crafting")
	FName RecipeId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Crafting")
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Crafting")
	TMap<ELastNeonResource, int32> Ingredients;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Crafting")
	EArtifactType ResultArtifact = EArtifactType::None;

	/** Wymagane wydane punkty intelektu (myślenie/magia). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Crafting")
	int32 RequiredIntellectPoints = 0;

	/** Wymagane wydane punkty umiejętności (fizyczne/przetrwanie). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Crafting")
	int32 RequiredSkillPoints = 0;
};

/** Posiadany artefakt z poziomem (ponowny crafting = ulepszenie). */
USTRUCT(BlueprintType)
struct FOwnedArtifact
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Crafting")
	EArtifactType Type = EArtifactType::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Crafting")
	int32 Level = 1;
};

/** Polska nazwa artefaktu do UI. */
inline FString GetArtifactDisplayName(EArtifactType Type)
{
	switch (Type)
	{
	case EArtifactType::NeonBlade:		return TEXT("Neonowe ostrze");
	case EArtifactType::RuneShield:		return TEXT("Runiczna tarcza");
	case EArtifactType::LightCharm:		return TEXT("Amulet światła");
	case EArtifactType::SurvivalKit:	return TEXT("Zestaw przetrwania");
	case EArtifactType::NeonLantern:	return TEXT("Neonowa latarnia");
	case EArtifactType::RuneAmulet:		return TEXT("Runiczny amulet");
	default:							return TEXT("Artefakt");
	}
}

/** Nazwa artefaktu dla hooków zadań (np. "LightCharm"). */
inline FName GetArtifactQuestName(EArtifactType Type)
{
	return FName(StaticEnum<EArtifactType>()->GetNameStringByValue(static_cast<int64>(Type)));
}
