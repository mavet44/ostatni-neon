#include "Seismic/EarthquakeCameraShake.h"
#include "Camera/Patterns/PerlinNoiseCameraShakePattern.h"

UEarthquakeCameraShake::UEarthquakeCameraShake()
{
	PerlinPattern = CreateDefaultSubobject<UPerlinNoiseCameraShakePattern>(TEXT("PerlinPattern"));
	RootShakePattern = PerlinPattern;

	PerlinPattern->Duration = 6.0f;
	PerlinPattern->BlendInTime = 0.3f;
	PerlinPattern->BlendOutTime = 1.5f;
	SetIntensity(1.0f);
}

void UEarthquakeCameraShake::SetIntensity(float Intensity)
{
	if (!PerlinPattern)
	{
		return;
	}
	const float Clamped = FMath::Clamp(Intensity, 0.0f, 3.0f);

	// Trzęsienie ziemi: najsilniejsze drżenie pionowe (Z) i kołysanie (roll).
	PerlinPattern->LocationAmplitudeMultiplier = FVector(2.0f, 2.0f, 3.0f) * Clamped;
	PerlinPattern->LocationFrequencyMultiplier = FVector(1.2f, 1.2f, 1.0f);
	PerlinPattern->RotationAmplitudeMultiplier = FRotator(1.2f, 1.2f, 1.8f) * Clamped;
	PerlinPattern->RotationFrequencyMultiplier = FRotator(1.0f, 1.0f, 1.0f);
	PerlinPattern->FOVAmplitudeMultiplier = 0.4f * Clamped;
	PerlinPattern->FOVFrequencyMultiplier = 0.8f;
}

void UEarthquakeCameraShake::SetShakeDuration(float DurationSeconds, float BlendOutSeconds)
{
	if (!PerlinPattern)
	{
		return;
	}
	PerlinPattern->Duration = FMath::Max(0.5f, DurationSeconds);
	PerlinPattern->BlendOutTime = FMath::Max(0.1f, BlendOutSeconds);
}
