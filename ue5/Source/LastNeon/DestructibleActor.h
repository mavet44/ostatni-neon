#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DestructibleActor.generated.h"

class UStaticMeshComponent;
class UDestructionComponent;

/**
 * Zniszczalny obiekt świata: drzewo, ruina, wrak, skała.
 * Po zniszczeniu znika (opcjonalnie respawn po czasie — świat żyje).
 * Multiplayer: aktor replikuje się; zniszczenie i respawn rozstrzyga serwer,
 * klienci odtwarzają widoczność/kolizję z replikowanego stanu zniszczenia.
 */
UCLASS()
class LASTNEON_API ADestructibleActor : public AActor
{
	GENERATED_BODY()

public:
	ADestructibleActor();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LastNeon")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LastNeon")
	TObjectPtr<UDestructionComponent> DestructionComponent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LastNeon")
	float RespawnSeconds = 0.0f;

	/** Czy obiekt jest obecnie zniszczony (ukryty). Ustawia serwer, widzą klienci. */
	UPROPERTY(ReplicatedUsing = OnRep_DestroyedState, Category = "LastNeon")
	bool bDestroyedState = false;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleDestroyed(AActor* DestroyedObject, AActor* Instigator);

	/** Klient: zastosuj stan zniszczenia z serwera (widoczność i kolizja). */
	UFUNCTION()
	void OnRep_DestroyedState();

private:
	FTimerHandle RespawnTimer;
	void Respawn();

	/** Widoczność/kolizja zgodna z bDestroyedState (serwer i klienci). */
	void ApplyDestroyedState();
};
