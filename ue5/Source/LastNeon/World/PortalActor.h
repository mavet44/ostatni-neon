#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/WorldMapTypes.h"
#include "PortalActor.generated.h"

class USphereComponent;
class UPointLightComponent;
class USceneComponent;

/**
 * Portal NEON-a — rzadka, magiczna alternatywa dla podróży drogą.
 *
 * Główny sposób podróży w ciągłym świecie Meta Universum to drogi
 * (pieszo lub pojazdem, bez ekranów ładowania). Portal skraca drogę
 * między odległymi regionami, ale kosztuje energię i manę, ma
 * cooldown, a NEON może go zamknąć przy wydarzeniach świata
 * (trzęsienie ziemi, burza neonowa w regionie portalu) — wtedy
 * zostaje droga. Portal nie zastępuje eksploracji: otwiera się
 * tylko dla gracza, który wcześniej dotarł do obu końców trasy
 * (bRequiresDiscovery, zapis odkryć w SaveGame gracza).
 *
 * Stawiany w edytorze w pozycjach POI portali (UWorldMapSubsystem)
 * albo spawnowany przez generator; PortalName wiąże go z trasą
 * FPortalRoute z mapy świata. Podróż: interakcja gracza ->
 * TravelThroughPortal (koszt survival, teleportacja pawna do
 * drugiego końca, aktualizacja regionu gracza w mapie świata).
 */
UCLASS()
class LASTNEON_API APortalActor : public AActor
{
	GENERATED_BODY()

public:
	APortalActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Nazwa trasy z UWorldMapSubsystem::GetPortalRoutes (np. "Portal_Bielsko_Warszawa"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal")
	FName PortalName = NAME_None;

	/** Czy gracz stoi przy portalu w regionie From (true) czy To (false)? */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal")
	bool bIsFromEnd = true;

	/** Portal działa tylko po odkryciu obu końców trasy przez gracza. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal")
	bool bRequiresDiscovery = true;

	/** Promień interakcji (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal")
	float InteractionRadius = 350.0f;

	/** Czy portal jest otwarty (NEON zamyka przy wydarzeniach świata). */
	UFUNCTION(BlueprintPure, Category = "Portal")
	bool IsPortalOpen() const;

	/** Powód zamknięcia portalu (UI): "" gdy otwarty. */
	UFUNCTION(BlueprintPure, Category = "Portal")
	FString GetClosedReason() const { return ClosedReason; }

	/**
	 * Podróż gracza przez portal: sprawdza otwarcie, odkrycie trasy,
	 * koszt energii i many oraz cooldown; teleportuje pawna na drugi
	 * koniec trasy i aktualizuje region gracza. Zwraca false z powodem
	 * w OutReason, gdy podróż jest niemożliwa.
	 */
	UFUNCTION(BlueprintCallable, Category = "Portal")
	bool TravelThroughPortal(AActor* Traveler, FString& OutReason);

	/** Trasa tego portalu z mapy świata; brak = false. */
	UFUNCTION(BlueprintPure, Category = "Portal")
	bool GetRoute(FPortalRoute& OutRoute) const;

protected:
	/** Bramka odkrycia trasy — nadpisywana przez SaveGame gracza w Blueprint. */
	UFUNCTION(BlueprintNativeEvent, Category = "Portal")
	bool HasTravelerDiscoveredRoute(AActor* Traveler) const;
	virtual bool HasTravelerDiscoveredRoute_Implementation(AActor* Traveler) const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Portal", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Portal", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USphereComponent> InteractionSphere;

	/** Neonowe światło portalu (kolor gaśnie, gdy NEON zamyka portal). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Portal", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UPointLightComponent> PortalLight;

private:
	/** Odświeża stan otwarcia z UNeonWorldSubsystem (wydarzenia świata). */
	void RefreshOpenState();

	FString ClosedReason;
	float CooldownRemaining = 0.0f;
	float PulseTime = 0.0f;
};
