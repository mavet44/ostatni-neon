#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LastNeonTypes.h"
#include "DestructionComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnObjectDestroyed, AActor*, DestroyedObject, AActor*, Instigator);

/**
 * Destrukcja obiektów świata (drzewa, ruiny, wraki).
 * Zasada Last Neon: za destrukcję NIE ma XP — tylko zasoby.
 * Multiplayer: wytrzymałość replikuje się do klientów (widok uszkodzeń),
 * ale zniszczenie i przyznanie zasobów wykonuje tylko serwer.
 */
UCLASS(ClassGroup = (LastNeon), meta = (BlueprintSpawnableComponent))
class LASTNEON_API UDestructionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDestructionComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Destruction")
	float MaxDurability = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, ReplicatedUsing = OnRep_Durability, Category = "Destruction")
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

	/** Obrażenia destrukcyjne: tylko autorytet (serwer przyznaje zasoby i czyny). */
	UFUNCTION(BlueprintCallable, Category = "Destruction")
	void ApplyDestructionDamage(float Amount, AActor* Instigator);

	UFUNCTION(BlueprintPure, Category = "Destruction")
	bool IsDestroyed() const { return Durability <= 0.0f; }

	UFUNCTION(BlueprintPure, Category = "Destruction")
	float GetDurabilityPercent() const { return MaxDurability > 0.0f ? Durability / MaxDurability : 0.0f; }

	/** Naprawa: przywraca wytrzymałość (nie wskrzesza zniszczonego obiektu). Tylko autorytet. */
	UFUNCTION(BlueprintCallable, Category = "Destruction")
	void RepairDurability(float Amount);

	/** Respawn obiektu: pełna wytrzymałość i ponowna zniszczalność. Tylko autorytet. */
	UFUNCTION(BlueprintCallable, Category = "Destruction")
	void ResetDestruction();

protected:
	/** Klient: wytrzymałość przyszła z serwera (miejsce na efekty uszkodzeń). */
	UFUNCTION()
	void OnRep_Durability();

private:
	bool bDestructionHandled = false;
};
