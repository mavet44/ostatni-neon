#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraShakeBase.h"
#include "EarthquakeCameraShake.generated.h"

class UPerlinNoiseCameraShakePattern;

/**
 * Drżenie kamery podczas trzęsienia ziemi (szum Perlina).
 *
 * SeismicSubsystem odtwarza ten shake przez
 * UGameplayStatics::PlayWorldCameraShake: zasięg odczuwania (promienie
 * wewnętrzny/zewnętrzny) rośnie z magnitudą, a natężenie maleje
 * z odległością od epicentrum — sąsiednie regiony czują tylko słabe
 * drżenie, bez zniszczeń. SetIntensity pozwala dodatkowo skalować
 * amplitudę (np. z Blueprintu albo dla wstrząsów wtórnych).
 */
UCLASS()
class LASTNEON_API UEarthquakeCameraShake : public UCameraShakeBase
{
	GENERATED_BODY()

public:
	UEarthquakeCameraShake();

	/**
	 * Skaluje amplitudę drżenia: 1.0 = wstrząs odczuwany umiarkowanie,
	 * ~2.0 = silny wstrząs przy epicentrum, 0.3 = dalekie, słabe drżenie.
	 */
	UFUNCTION(BlueprintCallable, Category = "Seismic")
	void SetIntensity(float Intensity);

	/** Ustawia czas trwania drżenia i zanikania (sekundy). */
	UFUNCTION(BlueprintCallable, Category = "Seismic")
	void SetShakeDuration(float DurationSeconds, float BlendOutSeconds);

private:
	UPROPERTY()
	TObjectPtr<UPerlinNoiseCameraShakePattern> PerlinPattern;
};
