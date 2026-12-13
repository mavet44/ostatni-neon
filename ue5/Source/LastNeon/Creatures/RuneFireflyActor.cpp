#include "Creatures/RuneFireflyActor.h"
#include "SurvivalComponent.h"
#include "WeatherSubsystem.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

ARuneFireflyActor::ARuneFireflyActor()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	MeshComponent->SetupAttachment(RootComponent);
	MeshComponent->SetCollisionProfileName(TEXT("NoCollision"));
	MeshComponent->SetCastShadow(false);

	LightComponent = CreateDefaultSubobject<UPointLightComponent>(TEXT("LightComponent"));
	LightComponent->SetupAttachment(RootComponent);
	LightComponent->SetLightColor(LightColor);
	LightComponent->SetIntensity(BaseLightIntensity);
	LightComponent->SetAttenuationRadius(LightAttenuationRadius);
	LightComponent->SetCastShadows(false);

	// Losowe fazy, żeby stado świetlików nie pulsowało synchronicznie.
	PhaseX = FMath::FRandRange(0.0f, 2.0f * PI);
	PhaseY = FMath::FRandRange(0.0f, 2.0f * PI);
	PhaseZ = FMath::FRandRange(0.0f, 2.0f * PI);
	CurrentIntensity = BaseLightIntensity;
}

void ARuneFireflyActor::BeginPlay()
{
	Super::BeginPlay();

	HomeLocation = GetActorLocation();
	AnchorLocation = HomeLocation;

	GetWorldTimerManager().SetTimer(AuraTimer, this, &ARuneFireflyActor::AuraTick, 1.0f, true);
	GetWorldTimerManager().SetTimer(EnvironmentTimer, this, &ARuneFireflyActor::EnvironmentTick, 2.0f, true);
	EnvironmentTick();
}

void ARuneFireflyActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	FlightTime += DeltaTime;

	// Lot wędrowny: suma sinusoid o różnych częstotliwościach daje
	// organiczny, nieprzewidywalny tor wokół kotwicy.
	const FVector Offset(
		FMath::Sin(FlightTime * 0.7f + PhaseX) * WanderAmplitude
			+ FMath::Sin(FlightTime * 1.9f + PhaseY) * WanderAmplitude * 0.25f,
		FMath::Sin(FlightTime * 0.9f + PhaseY) * WanderAmplitude
			+ FMath::Cos(FlightTime * 1.6f + PhaseX) * WanderAmplitude * 0.25f,
		FMath::Sin(FlightTime * 1.3f + PhaseZ) * WanderAmplitude * 0.35f);

	// Podczas deszczu świetlik opada pod osłonę (niżej i bliżej kotwicy).
	const float HideOffsetZ = bHiddenByRain ? -90.0f : 0.0f;
	SetActorLocation(AnchorLocation + Offset + FVector(0.0f, 0.0f, HideOffsetZ));

	// Pulsowanie światła; w burzy neonowej świetliki świecą mocniej.
	float TargetIntensity = BaseLightIntensity * (0.75f + 0.25f * FMath::Sin(FlightTime * 2.4f + PhaseZ));
	if (bStormBoost)
	{
		TargetIntensity *= 1.5f;
	}
	if (bHiddenByRain)
	{
		TargetIntensity = 0.0f;
	}
	CurrentIntensity = FMath::FInterpTo(CurrentIntensity, TargetIntensity, DeltaTime, 3.0f);
	LightComponent->SetIntensity(CurrentIntensity);

	// Całkowicie wygaszony świetlik znika też wizualnie.
	SetActorHiddenInGame(bHiddenByRain && CurrentIntensity < 1.0f);
}

void ARuneFireflyActor::AuraTick()
{
	if (bHiddenByRain)
	{
		return;
	}

	AActor* Player = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0);
	if (!Player || FVector::Dist(Player->GetActorLocation(), GetActorLocation()) > AuraRadius)
	{
		return;
	}

	if (USurvivalComponent* Survival = Player->FindComponentByClass<USurvivalComponent>())
	{
		// SurvivalComponent nie ma AddMana — dodajemy manę bezpośrednio
		// do publicznego pola z clampem. Dzięki temu aura kilku świetlików
		// sumuje się naturalnie i nie nadpisuje BonusManaRegen Echo.
		Survival->Mana = FMath::Clamp(Survival->Mana + ManaPerSecond, 0.0f, Survival->MaxMana);
	}
}

void ARuneFireflyActor::EnvironmentTick()
{
	// Pogoda: deszcz chowa świetlika, burza neonowa wzmacnia jego blask.
	if (UWeatherSubsystem* Weather = GetWorld()->GetSubsystem<UWeatherSubsystem>())
	{
		bHiddenByRain = Weather->IsRaining();
		bStormBoost = Weather->GetWeather() == ELastNeonWeather::NeonStorm;
	}

	// Kręgi runiczne przyciągają świetliki — kotwica dryfuje ku najbliższemu.
	TArray<AActor*> RuneCircles;
	UGameplayStatics::GetAllActorsWithTag(GetWorld(), FName(TEXT("RuneCircle")), RuneCircles);

	AActor* NearestCircle = nullptr;
	float NearestDistance = RuneCircleAttractionRadius;
	for (AActor* Circle : RuneCircles)
	{
		const float Distance = FVector::Dist(Circle->GetActorLocation(), GetActorLocation());
		if (Distance < NearestDistance)
		{
			NearestDistance = Distance;
			NearestCircle = Circle;
		}
	}

	const FVector DesiredAnchor = NearestCircle
		? NearestCircle->GetActorLocation() + FVector(0.0f, 0.0f, 120.0f)
		: HomeLocation;
	AnchorLocation = FMath::VInterpTo(AnchorLocation, DesiredAnchor, 2.0f, 0.25f);
}
