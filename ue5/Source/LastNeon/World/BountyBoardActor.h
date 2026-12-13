#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BountyBoardActor.generated.h"

class USphereComponent;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBountyBoardOpened, AActor*, Player);

/**
 * Tablica ogłoszeń łowców nagród — stoi w miastach i portach archipelagu
 * (POI BountyBoard z WorldMapSubsystem). Interakcja gracza odświeża
 * kontrakty z rdzenia NEON-a (ContractComponent) i otwiera UI kontraktów
 * (delegat OnBoardOpened podpinany przez HUD/Blueprint).
 */
UCLASS()
class LASTNEON_API ABountyBoardActor : public AActor
{
	GENERATED_BODY()

public:
	ABountyBoardActor();

	/** Interakcja gracza (E): odśwież kontrakty i otwórz UI tablicy. */
	UFUNCTION(BlueprintCallable, Category = "Contract")
	void Interact(AActor* Player);

	UPROPERTY(BlueprintAssignable, Category = "Contract")
	FOnBountyBoardOpened OnBoardOpened;

	UPROPERTY(EditAnywhere, Category = "Contract")
	float InteractionRadius = 320.0f;

protected:
	UPROPERTY(VisibleAnywhere, Category = "Contract")
	TObjectPtr<UStaticMeshComponent> BoardMesh;

	UPROPERTY(VisibleAnywhere, Category = "Contract")
	TObjectPtr<USphereComponent> InteractionSphere;
};
