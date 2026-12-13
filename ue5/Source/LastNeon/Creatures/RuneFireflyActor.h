#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RuneFireflyActor.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class UPointLightComponent;

/**
 * Świetlik runiczny — mała, świetlista istota magii Meta Universum.
 *
 * Lata wędrownie wokół punktu kotwicy (sinusoidy), pulsuje neonowym
 * światłem i roztacza aurę magii: gracz w zasięgu odzyskuje manę.
 * Przyciągają go kręgi runiczne (aktorzy z tagiem „RuneCircle").
 * Podczas deszczu chowa się: gaśnie i opada pod osłonę.
 *
 * Mesh (mała kula) przypisuje się w Blueprint; sam PointLight
 * wystarcza, by świetlik był widoczny nocą.
 */
UCLASS()
class LASTNEON_API ARuneFireflyActor : public AActor
{
	GENERATED_BODY()

public:
	ARuneFireflyActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Firefly")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Firefly")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Firefly")
	TObjectPtr<UPointLightComponent> LightComponent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firefly")
	FColor LightColor = FColor(120, 255, 200);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firefly")
	float BaseLightIntensity = 500.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firefly")
	float LightAttenuationRadius = 450.0f;

	/** Amplituda wędrówki wokół kotwicy (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firefly")
	float WanderAmplitude = 90.0f;

	/** Promień aury magii (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firefly|Aura")
	float AuraRadius = 350.0f;

	/** Mana przyznawana graczowi w aurze co sekundę. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firefly|Aura")
	float ManaPerSecond = 2.0f;

	/** Promień przyciągania do kręgów runicznych (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firefly")
	float RuneCircleAttractionRadius = 3000.0f;

private:
	void AuraTick();
	void EnvironmentTick();

	FVector AnchorLocation = FVector::ZeroVector;
	FVector HomeLocation = FVector::ZeroVector;
	float FlightTime = 0.0f;
	float PhaseX = 0.0f;
	float PhaseY = 0.0f;
	float PhaseZ = 0.0f;
	float CurrentIntensity = 0.0f;
	bool bHiddenByRain = false;
	bool bStormBoost = false;

	FTimerHandle AuraTimer;
	FTimerHandle EnvironmentTimer;
};
