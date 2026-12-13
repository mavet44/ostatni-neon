#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EchoCompanionActor.generated.h"

class UStaticMeshComponent;

/**
 * Echo — towarzysz AI Marcusa (admina), klasa Technomanta.
 * Dostępny wyłącznie w wersji administracyjnej gry.
 * Wykrywa zagrożenia, wzmacnia magię Marcusa, naprawia i leczy.
 */
UCLASS()
class LASTNEON_API AEchoCompanionActor : public AActor
{
	GENERATED_BODY()

public:
	AEchoCompanionActor();

	virtual void Tick(float DeltaTime) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Echo")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Echo")
	float FollowDistance = 180.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Echo")
	float HealAmount = 6.0f;

	UFUNCTION(BlueprintCallable, Category = "Echo")
	void SetFollowTarget(AActor* Target);

private:
	TWeakObjectPtr<AActor> FollowTarget;
	float SupportTimer = 0.0f;
	void SupportTick(float DeltaTime);
};
