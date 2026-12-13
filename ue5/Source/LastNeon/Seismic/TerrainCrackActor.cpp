#include "Seismic/TerrainCrackActor.h"
#include "Components/DecalComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "InventoryComponent.h"

ATerrainCrackActor::ATerrainCrackActor()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	DecalComponent = CreateDefaultSubobject<UDecalComponent>(TEXT("DecalComponent"));
	DecalComponent->SetupAttachment(RootComponent);
	// Decal projektuje wzdłuż osi X — obracamy go w dół, na grunt.
	DecalComponent->SetRelativeRotation(FRotator(-90.0f, 0.0f, 0.0f));
	DecalComponent->DecalSize = FVector(400.0f, 600.0f, 300.0f);

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	MeshComponent->SetupAttachment(RootComponent);
	// Tylko zapytania: gracz może namierzyć szczelinę (E), ale przez nią przechodzi.
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	MeshComponent->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	RunicLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("RunicLight"));
	RunicLight->SetupAttachment(RootComponent);
	RunicLight->SetRelativeLocation(FVector(0.0f, 0.0f, 60.0f));
	RunicLight->SetIntensity(0.0f); // włączane tylko dla szczelin runicznych
	RunicLight->SetLightColor(FColor(170, 90, 255));
	RunicLight->SetAttenuationRadius(600.0f);
}

void ATerrainCrackActor::BeginPlay()
{
	Super::BeginPlay();
	// Szczeliny postawione ręcznie w edytorze (bez InitializeCrack) też mają wyglądać i znikać.
	if (!bInitialized)
	{
		InitializeCrack(Magnitude, bRunic);
	}
}

void ATerrainCrackActor::InitializeCrack(float InMagnitude, bool bInRunic)
{
	Magnitude = FMath::Clamp(InMagnitude, 1.0f, 9.0f);
	bRunic = bInRunic;
	bInitialized = true;

	ApplyCrackVisuals();

	// Szczelina zasypuje się z czasem: 1 dzień gry = 24 h prawdziwego zegara.
	if (DespawnAfterSeconds > 0.0f)
	{
		SetLifeSpan(DespawnAfterSeconds);
	}
}

void ATerrainCrackActor::ApplyCrackVisuals()
{
	if (DecalComponent)
	{
		UMaterialInterface* Material = (bRunic && RunicDecalMaterial) ? RunicDecalMaterial.Get() : DecalMaterial.Get();
		if (Material)
		{
			DecalComponent->SetDecalMaterial(Material);
		}
		// Silniejszy wstrząs = dłuższa i szersza szczelina.
		const float Length = 500.0f + Magnitude * 120.0f;
		const float Width = 200.0f + Magnitude * 50.0f;
		DecalComponent->DecalSize = FVector(400.0f, Length, Width);
	}

	if (MeshComponent)
	{
		if (RubbleMesh)
		{
			MeshComponent->SetStaticMesh(RubbleMesh);
		}
		const float Scale = 0.6f + Magnitude * 0.12f;
		MeshComponent->SetRelativeScale3D(FVector(Scale, Scale, Scale));
	}

	if (RunicLight)
	{
		// Magia szczelin: runiczne szczeliny świecą fioletem run.
		RunicLight->SetIntensity(bRunic ? 1500.0f : 0.0f);
	}
}

bool ATerrainCrackActor::CollectRuneDust(AActor* Collector)
{
	if (!bRunic || bCollected || !Collector)
	{
		return false;
	}
	UInventoryComponent* Inventory = Collector->FindComponentByClass<UInventoryComponent>();
	if (!Inventory)
	{
		return false;
	}
	Inventory->AddResource(ELastNeonResource::RuneDust, RuneDustYield);
	bCollected = true;
	Destroy();
	return true;
}
