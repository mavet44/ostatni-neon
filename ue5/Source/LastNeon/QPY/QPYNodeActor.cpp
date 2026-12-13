#include "QPY/QPYNodeActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AQPYNodeActor::AQPYNodeActor()
{
	PrimaryActorTick.bCanEverTick = false;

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

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone"));

	// Bryła rdzenia koduje typ węzła: bramka = stożek, pole ochronne = walec,
	// ścieżka = kula na trasie, pozostałe = kula polecenia.
	switch (Node.Type)
	{
	case EQPYNodeType::Gate:
		if (ConeMesh.Succeeded()) CoreMesh->SetStaticMesh(ConeMesh.Object);
		break;
	case EQPYNodeType::SafetyGuard:
		if (CylinderMesh.Succeeded()) CoreMesh->SetStaticMesh(CylinderMesh.Object);
		break;
	case EQPYNodeType::Field:
		if (CubeMesh.Succeeded()) CoreMesh->SetStaticMesh(CubeMesh.Object);
		break;
	default:
		if (SphereMesh.Succeeded()) CoreMesh->SetStaticMesh(SphereMesh.Object);
		break;
	}
	CoreMesh->SetRelativeScale3D(FVector(1.6f));

	// Pole wpływu: skala podstawowej bryły (100 cm) do promienia pola.
	const float RadiusScale = FMath::Max(1.0f, Node.FieldRadiusCm / 50.0f);
	switch (Node.FieldShape)
	{
	case EQPYFieldShape::Box:
		if (CubeMesh.Succeeded()) FieldMesh->SetStaticMesh(CubeMesh.Object);
		FieldMesh->SetRelativeScale3D(FVector(RadiusScale));
		break;
	case EQPYFieldShape::Cylinder:
		if (CylinderMesh.Succeeded()) FieldMesh->SetStaticMesh(CylinderMesh.Object);
		FieldMesh->SetRelativeScale3D(FVector(RadiusScale, RadiusScale, 8.0f));
		break;
	case EQPYFieldShape::PathCorridor:
		// Korytarz ścieżki rysuje aktor krawędzi/ścieżki; przy węźle zostaje mały marker.
		if (SphereMesh.Succeeded()) FieldMesh->SetStaticMesh(SphereMesh.Object);
		FieldMesh->SetRelativeScale3D(FVector(4.0f));
		break;
	case EQPYFieldShape::Sphere:
	default:
		if (SphereMesh.Succeeded()) FieldMesh->SetStaticMesh(SphereMesh.Object);
		FieldMesh->SetRelativeScale3D(FVector(RadiusScale));
		break;
	}
	FieldMesh->SetVisibility(Node.FieldShape != EQPYFieldShape::PathCorridor);

	GlowLight->AttenuationRadius = FMath::Clamp(Node.FieldRadiusCm, 2500.0f, 12000.0f);
	ApplyMaterialColor(CoreMesh, NodeMaterial, Color);
	ApplyMaterialColor(FieldMesh, FieldMaterial, Color);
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
