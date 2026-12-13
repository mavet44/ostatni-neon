#pragma once

#include "CoreMinimal.h"
#include "LastNeonTypes.h"
#include "BuildingTypes.generated.h"

/** Typy systemu budowania Last Neon (schronienia gracza). */

/** Elementy budowli stawiane przez gracza. */
UENUM(BlueprintType)
enum class EBuildingPiece : uint8
{
	Foundation	UMETA(DisplayName = "Fundament"),
	Wall		UMETA(DisplayName = "Ściana"),
	Roof		UMETA(DisplayName = "Dach"),
	Campfire	UMETA(DisplayName = "Ognisko"),
	Chest		UMETA(DisplayName = "Skrzynia"),
	Workbench	UMETA(DisplayName = "Stół warsztatowy")
};

/** Koszt postawienia elementu budowli. */
USTRUCT(BlueprintType)
struct FBuildingPieceCost
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Building")
	EBuildingPiece Piece = EBuildingPiece::Foundation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Building")
	TMap<ELastNeonResource, int32> Costs;
};

/** Polska nazwa elementu budowli do UI. */
inline FString GetBuildingPieceDisplayName(EBuildingPiece Piece)
{
	switch (Piece)
	{
	case EBuildingPiece::Foundation:	return TEXT("Fundament");
	case EBuildingPiece::Wall:			return TEXT("Ściana");
	case EBuildingPiece::Roof:			return TEXT("Dach");
	case EBuildingPiece::Campfire:		return TEXT("Ognisko");
	case EBuildingPiece::Chest:			return TEXT("Skrzynia");
	case EBuildingPiece::Workbench:		return TEXT("Stół warsztatowy");
	default:							return TEXT("Budowla");
	}
}

/** Nazwa elementu dla hooków zadań (np. "Campfire"). */
inline FName GetBuildingPieceQuestName(EBuildingPiece Piece)
{
	return FName(StaticEnum<EBuildingPiece>()->GetNameStringByValue(static_cast<int64>(Piece)));
}
