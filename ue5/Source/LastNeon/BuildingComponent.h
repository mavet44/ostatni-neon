#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LastNeonTypes.h"
#include "BuildingTypes.h"
#include "BuildingComponent.generated.h"

class ABuildingPieceActor;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnStructureBuilt, EBuildingPiece, Piece, ABuildingPieceActor*, BuiltActor);

/**
 * Budowanie schronień: koszty, walidacja miejsca (ślad na ziemi,
 * dystans od gracza), konsumpcja zasobów i spawn elementu budowli.
 */
UCLASS(ClassGroup = (LastNeon), meta = (BlueprintSpawnableComponent))
class LASTNEON_API UBuildingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBuildingComponent();

	UPROPERTY(BlueprintAssignable, Category = "Building")
	FOnStructureBuilt OnStructureBuilt;

	/** Klasa aktora budowli (Blueprinty potomne ustawią meshe). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building")
	TSubclassOf<ABuildingPieceActor> BuildingPieceClass;

	/** Maksymalny dystans budowy od gracza. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building")
	float MaxBuildDistance = 600.0f;

	UFUNCTION(BlueprintPure, Category = "Building")
	TArray<FBuildingPieceCost> GetAllCosts() const;

	UFUNCTION(BlueprintPure, Category = "Building")
	FBuildingPieceCost GetCost(EBuildingPiece Piece) const;

	/** Czy gracz ma zasoby na dany element. */
	UFUNCTION(BlueprintPure, Category = "Building")
	bool CanAfford(EBuildingPiece Piece) const;

	/**
	 * Stawia element w miejscu: trace w dół szuka ziemi, dystans <= MaxBuildDistance.
	 * Zwraca postawionego aktora albo nullptr przy nieudanej walidacji.
	 */
	UFUNCTION(BlueprintCallable, Category = "Building")
	ABuildingPieceActor* BuildAt(EBuildingPiece Piece, FVector Location, FRotator Rotation);

private:
	/** Trace w dół: znajduje punkt ziemi pod miejscem budowy. */
	bool FindGroundPoint(const FVector& Location, FVector& OutGroundPoint) const;

	UPROPERTY(SaveGame, Category = "Building")
	TArray<FBuildingPieceCost> Costs;
};
