#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LastNeonTypes.h"
#include "DestructionComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnObjectDestroyed, AActor*, DestroyedObject, AActor*, Instigator);

/**
 * Destrukcja obiektów świata (drzewa, ruiny, wraki).
 * Zasada Last Neon: za destrukcję NIE ma XP — tylko zasoby.
 */
UCLASS(ClassGroup = (LastNeon), meta = (BlueprintSpawnableComponent))
class LASTNEON_API UDestructionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDestructionComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Destruction")
	float MaxDurability = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Destruction")
	float Durability = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Destruction")
	ELastNeonResource YieldResource = ELastNeonResource::Wood;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Destruction")
	int32 YieldAmount = 3;

	/** Czy zniszczenie tego obiektu jest czynem winnym (np. cudza własność). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Destruction")
	bool bCountsAsGuiltyDeed = false;

	/** Nazwa celu zadań niszczenia (np. „RuneStone"). NAME_None = nazwa klasy aktora. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Destruction")
	FName QuestTargetName = NAME_None;

	UPROPERTY(BlueprintAssignable, Category = "Destruction")
	FOnObjectDestroyed OnObjectDestroyed;

	UFUNCTION(BlueprintCallable, Category = "Destruction")
	void ApplyDestructionDamage(float Amount, AActor* Instigator);

	UFUNCTION(BlueprintPure, Category = "Destruction")
	bool IsDestroyed() const { return Durability <= 0.0f; }

private:
	bool bDestructionHandled = false;
};
