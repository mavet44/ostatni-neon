#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeaponTypes.h"
#include "GuildHideoutActor.generated.h"

class USphereComponent;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGuildHideoutOpened, AActor*, Player);

/**
 * Kryjówka gildii zabójców — ukryta siedziba w ruinach portowych
 * (POI GuildHideout: Kraków, Szczecin, Warszawa). Kontakt gildii
 * (NPC roli GuildContact) oferuje tajne zlecenia i trucizny.
 * Gildia chroni swoich: członkowie z reputacją >= 80 dostają kryjówki
 * i fałszywą tożsamość (plotka o ich zabójstwach nie dociera do NPC,
 * ale NEON jako karma zna prawdę i karma wraca w czasie).
 */
UCLASS()
class LASTNEON_API AGuildHideoutActor : public AActor
{
	GENERATED_BODY()

public:
	AGuildHideoutActor();

	/** Interakcja gracza (E): otwórz zlecenia gildii (UI kontraktów, zakładka gildii). */
	UFUNCTION(BlueprintCallable, Category = "Contract|Guild")
	void Interact(AActor* Player);

	/** Kupno trucizny gildii za monety (crafting alternatywny: WeaponComponent). */
	UFUNCTION(BlueprintCallable, Category = "Contract|Guild")
	bool BuyPoison(AActor* Player, EPoisonType PoisonType);

	/** Czy gildia chroni gracza (kryjówka + fałszywa tożsamość). */
	UFUNCTION(BlueprintPure, Category = "Contract|Guild")
	bool IsPlayerProtected(AActor* Player) const;

	UPROPERTY(BlueprintAssignable, Category = "Contract|Guild")
	FOnGuildHideoutOpened OnHideoutOpened;

	UPROPERTY(EditAnywhere, Category = "Contract|Guild")
	float InteractionRadius = 320.0f;

protected:
	UPROPERTY(VisibleAnywhere, Category = "Contract|Guild")
	TObjectPtr<UStaticMeshComponent> HideoutMesh;

	UPROPERTY(VisibleAnywhere, Category = "Contract|Guild")
	TObjectPtr<USphereComponent> InteractionSphere;
};
