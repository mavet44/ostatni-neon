#include "BuildingComponent.h"
#include "BuildingPieceActor.h"
#include "InventoryComponent.h"
#include "QuestComponent.h"
#include "Engine/World.h"

UBuildingComponent::UBuildingComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	BuildingPieceClass = ABuildingPieceActor::StaticClass();

	auto AddCost = [this](EBuildingPiece Piece, TMap<ELastNeonResource, int32> CostMap)
	{
		FBuildingPieceCost Cost;
		Cost.Piece = Piece;
		Cost.Costs = CostMap;
		Costs.Add(Cost);
	};

	AddCost(EBuildingPiece::Foundation, { { ELastNeonResource::Wood, 4 }, { ELastNeonResource::Stone, 2 } });
	AddCost(EBuildingPiece::Wall, { { ELastNeonResource::Wood, 3 } });
	AddCost(EBuildingPiece::Roof, { { ELastNeonResource::Wood, 4 } });
	AddCost(EBuildingPiece::Campfire, { { ELastNeonResource::Wood, 3 }, { ELastNeonResource::Stone, 2 } });
	AddCost(EBuildingPiece::Chest, { { ELastNeonResource::Wood, 5 }, { ELastNeonResource::Scrap, 2 } });
	AddCost(EBuildingPiece::Workbench, { { ELastNeonResource::Wood, 6 }, { ELastNeonResource::Scrap, 4 } });
}

TArray<FBuildingPieceCost> UBuildingComponent::GetAllCosts() const
{
	return Costs;
}

FBuildingPieceCost UBuildingComponent::GetCost(EBuildingPiece Piece) const
{
	for (const FBuildingPieceCost& Cost : Costs)
	{
		if (Cost.Piece == Piece)
		{
			return Cost;
		}
	}
	FBuildingPieceCost Empty;
	Empty.Piece = Piece;
	return Empty;
}

bool UBuildingComponent::CanAfford(EBuildingPiece Piece) const
{
	AActor* Owner = GetOwner();
	UInventoryComponent* Inventory = Owner ? Owner->FindComponentByClass<UInventoryComponent>() : nullptr;
	if (!Inventory)
	{
		return false;
	}
	const FBuildingPieceCost Cost = GetCost(Piece);
	for (const TPair<ELastNeonResource, int32>& Entry : Cost.Costs)
	{
		if (Inventory->GetResourceCount(Entry.Key) < Entry.Value)
		{
			return false;
		}
	}
	return true;
}

bool UBuildingComponent::FindGroundPoint(const FVector& Location, FVector& OutGroundPoint) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const FVector Start = Location + FVector(0.0f, 0.0f, 250.0f);
	const FVector End = Location - FVector(0.0f, 0.0f, 600.0f);

	FCollisionQueryParams Params;
	Params.bTraceComplex = false;
	if (AActor* Owner = GetOwner())
	{
		Params.AddIgnoredActor(Owner);
	}

	FHitResult Hit;
	if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_WorldStatic, Params))
	{
		OutGroundPoint = Hit.ImpactPoint;
		return true;
	}
	return false;
}

ABuildingPieceActor* UBuildingComponent::BuildAt(EBuildingPiece Piece, FVector Location, FRotator Rotation)
{
	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	if (!World || !Owner || !BuildingPieceClass)
	{
		return nullptr;
	}

	// Walidacja: budować można tylko w zasięgu gracza.
	if (FVector::Dist(Owner->GetActorLocation(), Location) > MaxBuildDistance)
	{
		return nullptr;
	}

	// Walidacja: element musi stać na ziemi (ślad w dół).
	FVector GroundPoint;
	if (!FindGroundPoint(Location, GroundPoint))
	{
		return nullptr;
	}

	if (!CanAfford(Piece))
	{
		return nullptr;
	}

	UInventoryComponent* Inventory = Owner->FindComponentByClass<UInventoryComponent>();
	if (!Inventory)
	{
		return nullptr;
	}
	const FBuildingPieceCost Cost = GetCost(Piece);
	for (const TPair<ELastNeonResource, int32>& Entry : Cost.Costs)
	{
		if (!Inventory->ConsumeResource(Entry.Key, Entry.Value))
		{
			return nullptr; // CanAfford gwarantuje powodzenie; bezpiecznik
		}
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = Owner;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	ABuildingPieceActor* Built = World->SpawnActor<ABuildingPieceActor>(
		BuildingPieceClass, GroundPoint, Rotation, SpawnParams);
	if (!Built)
	{
		return nullptr;
	}
	Built->InitializePiece(Piece);

	if (UQuestComponent* Quests = Owner->FindComponentByClass<UQuestComponent>())
	{
		Quests->NotifyStructureBuilt(GetBuildingPieceQuestName(Piece));
	}

	OnStructureBuilt.Broadcast(Piece, Built);
	return Built;
}
