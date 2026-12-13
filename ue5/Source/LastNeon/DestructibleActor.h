#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DestructibleActor.generated.h"

class UStaticMeshComponent;
class UDestructionComponent;

/**
 * Zniszczalny obiekt świata: drzewo, ruina, wrak, skała.
 * Po zniszczeniu znika (opcjonalnie respawn po czasie — świat żyje).
 */
UCLASS()
class LASTNEON_API ADestructibleActor : public AActor
{
	GENERATED_BODY()

public:
	ADestructibleActor();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LastNeon")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LastNeon")
	TObjectPtr<UDestructionComponent> DestructionComponent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LastNeon")
	float RespawnSeconds = 0.0f;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleDestroyed(AActor* DestroyedObject, AActor* Instigator);

private:
	FTimerHandle RespawnTimer;
	void Respawn();
};
