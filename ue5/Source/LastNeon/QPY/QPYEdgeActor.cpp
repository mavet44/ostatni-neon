#include "QPY/QPYEdgeActor.h"
#include "Components/SplineComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AQPYEdgeActor::AQPYEdgeActor()
{
	PrimaryActorTick.bCanEverTick = false;

	Spline = CreateDefaultSubobject<USplineComponent>(TEXT("Spline"));
	RootComponent = Spline;

	Beads = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Beads"));
	Beads->SetupAttachment(RootComponent);
	Beads->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Beads->SetCastShadow(false);

	ArrowHead = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ArrowHead"));
	ArrowHead->SetupAttachment(RootComponent);
	ArrowHead->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ArrowHead->SetCastShadow(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere"));
	if (SphereMesh.Succeeded())
	{
		Beads->SetStaticMesh(SphereMesh.Object);
	}
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone"));
	if (ConeMesh.Succeeded())
	{
		ArrowHead->SetStaticMesh(ConeMesh.Object);
	}
}

FLinearColor AQPYEdgeActor::ColorForEdgeType() const
{
	switch (Edge.Type)
	{
	case EQPYEdgeType::Inhibits:	return FLinearColor(0.1f, 1.0f, 0.45f);
	case EQPYEdgeType::Amplifies:	return FLinearColor(1.0f, 0.45f, 0.1f);
	case EQPYEdgeType::Path:		return FLinearColor(0.15f, 0.85f, 1.0f);
	case EQPYEdgeType::DataFlow:	return FLinearColor(0.45f, 0.65f, 1.0f);
	case EQPYEdgeType::Triggers:	return FLinearColor(1.0f, 0.85f, 0.2f);
	case EQPYEdgeType::Requires:	return FLinearColor(0.8f, 0.8f, 0.8f);
	case EQPYEdgeType::DecisionFlow:
	default:						return FLinearColor(0.2f, 1.0f, 0.9f);
	}
}

void AQPYEdgeActor::InitializeEdge(const FQPYEdge& InEdge, const FVector& FromLocation, const FVector& ToLocation)
{
	Edge = InEdge;
	EdgeColor = ColorForEdgeType();

	TArray<FVector> Points;
	Points.Add(FromLocation);
	for (const FVector& Waypoint : Edge.WaypointsCm)
	{
		Points.Add(Waypoint);
	}
	Points.Add(ToLocation);
	BuildSpline(Points);
	SetQPYActive(false, 0.0f);
}

void AQPYEdgeActor::InitializePath(const FName& PathId, const TArray<FVector>& WaypointsCm, const FLinearColor& Color)
{
	Edge = FQPYEdge();
	Edge.Id = PathId;
	Edge.Type = EQPYEdgeType::Path;
	Edge.WaypointsCm = WaypointsCm;
	EdgeColor = Color;
	BuildSpline(WaypointsCm);
	SetQPYActive(true, 0.65f);
}

void AQPYEdgeActor::BuildSpline(const TArray<FVector>& WorldPoints)
{
	SetActorLocation(FVector::ZeroVector);
	Spline->ClearSplinePoints(false);
	for (const FVector& Point : WorldPoints)
	{
		Spline->AddSplinePoint(Point, ESplineCoordinateSpace::World, false);
	}
	Spline->UpdateSpline();
	RebuildBeads();

	const int32 NumPoints = Spline->GetNumberOfSplinePoints();
	if (NumPoints >= 2)
	{
		const FVector End = Spline->GetLocationAtSplinePoint(NumPoints - 1, ESplineCoordinateSpace::World);
		const FVector Direction = Spline->GetDirectionAtSplinePoint(NumPoints - 1, ESplineCoordinateSpace::World);
		ArrowHead->SetWorldLocation(End);
		ArrowHead->SetWorldRotation(Direction.Rotation() + FRotator(90.0f, 0.0f, 0.0f));
		ArrowHead->SetWorldScale3D(FVector(1.4f));
	}
	if (EdgeMaterial)
	{
		if (UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(EdgeMaterial, this))
		{
			Dynamic->SetVectorParameterValue(TEXT("Color"), EdgeColor);
			Dynamic->SetVectorParameterValue(TEXT("EmissiveColor"), EdgeColor);
			Beads->SetMaterial(0, Dynamic);
			ArrowHead->SetMaterial(0, Dynamic);
		}
	}
}

void AQPYEdgeActor::RebuildBeads()
{
	Beads->ClearInstances();
	const float Length = Spline->GetSplineLength();
	if (Length <= 0.0f)
	{
		return;
	}
	const float Step = FMath::Clamp(Length / 40.0f, 2500.0f, 15000.0f);
	// Wiązanie molekularne: koraliki-elektrony w 1/2/3 równoległych liniach.
	const int32 BondLines = GetBondLineCount(GetBondOrder());
	const float BondSpacing = 260.0f;
	for (float Distance = 0.0f; Distance <= Length; Distance += Step)
	{
		const FVector Location = Spline->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
		const FVector Direction = Spline->GetDirectionAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
		FVector Side = FVector::CrossProduct(Direction, FVector::UpVector);
		if (Side.IsNearlyZero())
		{
			Side = FVector::RightVector;
		}
		Side.Normalize();
		for (int32 Line = 0; Line < BondLines; ++Line)
		{
			const float Offset = (Line - (BondLines - 1) * 0.5f) * BondSpacing;
			FTransform Transform;
			Transform.SetLocation(Location + Side * Offset);
			Transform.SetScale3D(FVector(0.85f));
			Beads->AddInstance(Transform);
		}
	}
}

void AQPYEdgeActor::SetQPYActive(bool bInActive, float Signal)
{
	bActive = bInActive;
	const float Scale = bActive ? 1.25f + FMath::Clamp(Signal, 0.0f, 1.0f) * 0.75f : 0.85f;
	ArrowHead->SetWorldScale3D(FVector(Scale));
	Beads->SetVisibility(true);
}
