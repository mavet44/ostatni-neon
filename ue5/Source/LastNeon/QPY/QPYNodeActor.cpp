#include "QPY/QPYNodeActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AQPYNodeActor::AQPYNodeActor()
{
	// Atom żyje: elektrony krążą, chmura elektronowa pulsuje.
	PrimaryActorTick.bCanEverTick = true;

	CoreMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CoreMesh"));
	RootComponent = CoreMesh;
	CoreMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CoreMesh->SetCastShadow(false);

	FieldMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FieldMesh"));
	FieldMesh->SetupAttachment(RootComponent);
	FieldMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FieldMesh->SetCastShadow(false);

	GlowLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("GlowLight"));
	GlowLight->SetupAttachment(RootComponent);
	GlowLight->SetCastShadows(false);
	GlowLight->Intensity = 2500.0f;
	GlowLight->AttenuationRadius = 5000.0f;

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(RootComponent);
	Label->SetRelativeLocation(FVector(0.0f, 0.0f, 180.0f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetWorldSize(90.0f);
	Label->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere"));
	if (SphereMesh.Succeeded())
	{
		CoreMesh->SetStaticMesh(SphereMesh.Object);
		FieldMesh->SetStaticMesh(SphereMesh.Object);
	}
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder"));

	// Powłoki elektronowe: trzy pierścienie orbit o różnych nachyleniach.
	for (int32 Shell = 0; Shell < 3; ++Shell)
	{
		UStaticMeshComponent* Ring = CreateDefaultSubobject<UStaticMeshComponent>(
			*FString::Printf(TEXT("OrbitRing%d"), Shell));
		Ring->SetupAttachment(RootComponent);
		Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Ring->SetCastShadow(false);
		if (CylinderMesh.Succeeded())
		{
			Ring->SetStaticMesh(CylinderMesh.Object);
		}
		OrbitRings.Add(Ring);
	}
	Electrons = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Electrons"));
	Electrons->SetupAttachment(RootComponent);
	Electrons->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Electrons->SetCastShadow(false);
	if (SphereMesh.Succeeded())
	{
		Electrons->SetStaticMesh(SphereMesh.Object);
	}
}

void AQPYNodeActor::InitializeNode(const FQPYNode& InNode)
{
	Node = InNode;
	SetActorLocation(Node.PositionCm);
	ApplyNodeVisuals();
	SetQPYActive(false, 0.0f);
}

FLinearColor AQPYNodeActor::DomainColor() const
{
	switch (Node.Domain)
	{
	case EQPYDomain::Seismic:
		return Node.bSafetyGuard ? FLinearColor(0.1f, 1.0f, 0.45f) : FLinearColor(1.0f, 0.25f, 0.08f);
	case EQPYDomain::Migration:	return FLinearColor(0.15f, 0.85f, 1.0f);
	case EQPYDomain::Fate:		return FLinearColor(1.0f, 0.75f, 0.2f);
	case EQPYDomain::Weather:	return FLinearColor(0.45f, 0.65f, 1.0f);
	case EQPYDomain::QBRAINTime:return FLinearColor(0.75f, 0.3f, 1.0f);
	case EQPYDomain::Evolution:	return FLinearColor(0.3f, 1.0f, 0.55f);
	case EQPYDomain::Portal:	return FLinearColor(1.0f, 0.3f, 0.9f);
	case EQPYDomain::Admin:		return FLinearColor(1.0f, 1.0f, 1.0f);
	case EQPYDomain::Generic:
	default:					return FLinearColor(0.2f, 1.0f, 0.9f);
	}
}

void AQPYNodeActor::ApplyMaterialColor(UStaticMeshComponent* Mesh, UMaterialInterface* Material, const FLinearColor& Color) const
{
	if (!Mesh || !Material)
	{
		return;
	}
	if (UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(Material, const_cast<AQPYNodeActor*>(this)))
	{
		Dynamic->SetVectorParameterValue(TEXT("Color"), Color);
		Dynamic->SetVectorParameterValue(TEXT("EmissiveColor"), Color);
		Dynamic->SetVectorParameterValue(TEXT("BaseColor"), Color);
		Mesh->SetMaterial(0, Dynamic);
	}
}

void AQPYNodeActor::ApplyNodeVisuals()
{
	const FLinearColor Color = DomainColor();
	GlowLight->SetLightColor(Color);
	Label->SetText(FText::FromString(Node.Name.IsEmpty() ? Node.Id.ToString() : Node.Name));
	Label->SetTextRenderColor(Color.ToFColor(true));

	static UStaticMesh* SphereMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere"));
	static UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube"));
	static UStaticMesh* CylinderMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder"));
	static UStaticMesh* ConeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone"));

	// Bryła rdzenia koduje typ węzła: bramka = stożek, pole ochronne = walec,
	// ścieżka = kula na trasie, pozostałe = kula polecenia.
	switch (Node.Type)
	{
	case EQPYNodeType::Gate:
		if (ConeMesh) CoreMesh->SetStaticMesh(ConeMesh);
		break;
	case EQPYNodeType::SafetyGuard:
		if (CylinderMesh) CoreMesh->SetStaticMesh(CylinderMesh);
		break;
	case EQPYNodeType::Field:
		if (CubeMesh) CoreMesh->SetStaticMesh(CubeMesh);
		break;
	default:
		if (SphereMesh) CoreMesh->SetStaticMesh(SphereMesh);
		break;
	}
	CoreMesh->SetRelativeScale3D(FVector(1.6f));

	// Pole wpływu: skala podstawowej bryły (100 cm) do promienia pola.
	const float RadiusScale = FMath::Max(1.0f, Node.FieldRadiusCm / 50.0f);
	switch (Node.FieldShape)
	{
	case EQPYFieldShape::Box:
		if (CubeMesh) FieldMesh->SetStaticMesh(CubeMesh);
		FieldMesh->SetRelativeScale3D(FVector(RadiusScale));
		break;
	case EQPYFieldShape::Cylinder:
		if (CylinderMesh) FieldMesh->SetStaticMesh(CylinderMesh);
		FieldMesh->SetRelativeScale3D(FVector(RadiusScale, RadiusScale, 8.0f));
		break;
	case EQPYFieldShape::PathCorridor:
		// Korytarz ścieżki rysuje aktor krawędzi/ścieżki; przy węźle zostaje mały marker.
		if (SphereMesh) FieldMesh->SetStaticMesh(SphereMesh);
		FieldMesh->SetRelativeScale3D(FVector(4.0f));
		break;
	case EQPYFieldShape::Sphere:
	default:
		if (SphereMesh) FieldMesh->SetStaticMesh(SphereMesh);
		FieldMesh->SetRelativeScale3D(FVector(RadiusScale));
		break;
	}
	FieldMesh->SetVisibility(Node.FieldShape != EQPYFieldShape::PathCorridor);

	GlowLight->AttenuationRadius = FMath::Clamp(Node.FieldRadiusCm, 2500.0f, 12000.0f);
	ApplyMaterialColor(CoreMesh, NodeMaterial, Color);
	ApplyMaterialColor(FieldMesh, FieldMaterial, Color);
	FieldBaseScale = FieldMesh->GetRelativeScale3D().X;
	BuildAtomVisuals();
}

FVector AQPYNodeActor::ElectronPosition(int32 Shell, int32 ElectronIndex) const
{
	const FQPYAtomVisual& Atom = Node.AtomVisual;
	const float Radius = Atom.OrbitRadiusCm * FMath::Pow(1.45f, static_cast<float>(Shell));
	const int32 PerShell = FMath::Max(1, Atom.ElectronsPerShell);
	const float Angle = OrbitTime * Atom.OrbitSpeedDegPerSec * (Shell % 2 == 0 ? 1.0f : -0.7f)
		+ 360.0f * ElectronIndex / PerShell + Shell * 37.0f;
	const float Rad = FMath::DegreesToRadians(Angle);
	// Nachylenie powłoki: każda orbita ma własną płaszczyznę (wzór atomu).
	const float Tilt = FMath::DegreesToRadians(28.0f * Shell + 12.0f);
	const FVector Local(FMath::Cos(Rad) * Radius, FMath::Sin(Rad) * Radius * FMath::Cos(Tilt),
		FMath::Sin(Rad) * Radius * FMath::Sin(Tilt));
	return Local;
}

void AQPYNodeActor::BuildAtomVisuals()
{
	const FQPYAtomVisual& Atom = Node.AtomVisual;
	const FLinearColor Color = DomainColor();
	const int32 Shells = FMath::Clamp(Atom.ElectronShells, 1, 3);
	for (int32 Shell = 0; Shell < OrbitRings.Num(); ++Shell)
	{
		UStaticMeshComponent* Ring = OrbitRings[Shell];
		if (!Ring)
		{
			continue;
		}
		Ring->SetVisibility(Shell < Shells);
		if (Shell < Shells)
		{
			const float Radius = Atom.OrbitRadiusCm * FMath::Pow(1.45f, static_cast<float>(Shell));
			// Pierścień orbity: cienki walec o promieniu powłoki, nachylony jak płaszczyzna orbity.
			Ring->SetRelativeScale3D(FVector(Radius / 50.0f, Radius / 50.0f, 0.02f));
			Ring->SetRelativeRotation(FRotator(28.0f * Shell + 12.0f, Shell * 37.0f, 0.0f));
			ApplyMaterialColor(Ring, NodeMaterial, Color);
		}
	}
	Electrons->ClearInstances();
	for (int32 Shell = 0; Shell < Shells; ++Shell)
	{
		for (int32 Electron = 0; Electron < FMath::Max(1, Atom.ElectronsPerShell); ++Electron)
		{
			FTransform Transform;
			Transform.SetLocation(ElectronPosition(Shell, Electron));
			Transform.SetScale3D(FVector(0.32f));
			Electrons->AddInstance(Transform);
		}
	}
	ApplyMaterialColor(Electrons, NodeMaterial, Color);
}

void AQPYNodeActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	OrbitTime += DeltaSeconds;
	const FQPYAtomVisual& Atom = Node.AtomVisual;
	const int32 Shells = FMath::Clamp(Atom.ElectronShells, 1, 3);
	const int32 PerShell = FMath::Max(1, Atom.ElectronsPerShell);
	int32 InstanceIndex = 0;
	const int32 InstanceCount = Electrons->GetInstanceCount();
	for (int32 Shell = 0; Shell < Shells; ++Shell)
	{
		for (int32 Electron = 0; Electron < PerShell; ++Electron, ++InstanceIndex)
		{
			FTransform Transform;
			Transform.SetLocation(ElectronPosition(Shell, Electron));
			Transform.SetScale3D(FVector(0.32f));
			if (InstanceIndex < InstanceCount)
			{
				Electrons->UpdateInstanceTransform(InstanceIndex, Transform, false, false, true);
			}
		}
	}
	// Chmura elektronowa (pole wpływu) lekko pulsuje — atom oddycha.
	if (FieldMesh->IsVisible() && FieldBaseScale > 0.0f)
	{
		const float Pulse = 1.0f + Atom.CloudPulse * FMath::Sin(OrbitTime * 1.7f);
		const FVector Base = FieldMesh->GetRelativeScale3D();
		FieldMesh->SetRelativeScale3D(FVector(FieldBaseScale * Pulse, FieldBaseScale * Pulse, Base.Z));
	}
}

void AQPYNodeActor::SetQPYActive(bool bInActive, float Strength)
{
	bActive = bInActive;
	const float ClampedStrength = FMath::Clamp(Strength, 0.0f, 1.0f);
	GlowLight->Intensity = bActive ? 2500.0f + 6500.0f * ClampedStrength : 1200.0f;
	CoreMesh->SetRelativeScale3D(FVector(bActive ? 2.2f : 1.6f));
}

void AQPYNodeActor::SetLabelVisible(bool bVisible)
{
	Label->SetVisibility(bVisible);
}

void AQPYNodeActor::SetFieldVisible(bool bVisible)
{
	FieldMesh->SetVisibility(bVisible && Node.FieldShape != EQPYFieldShape::PathCorridor);
}
