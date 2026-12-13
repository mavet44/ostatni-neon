#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QPY/QPYTypes.h"
#include "QPYEdgeActor.generated.h"

class USplineComponent;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UMaterialInterface;

/**
 * Wizualizacja krawędzi QPY SPATIAL: świecąca ścieżka przepływu
 * danych/decyzji między węzłami programu NEON-a.
 *
 * Krawędź jest geometrią programu: spline prowadzi sygnał przez
 * przestrzeń świata, a koraliki instancji pokazują kierunek do
 * węzła docelowego. Ścieżki migracji używają tego samego aktora
 * z punktami trasy gatunku.
 */
UCLASS()
class LASTNEON_API AQPYEdgeActor : public AActor
{
	GENERATED_BODY()

public:
	AQPYEdgeActor();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QPY|Visualization")
	TObjectPtr<UMaterialInterface> EdgeMaterial;

	UPROPERTY(BlueprintReadOnly, Category = "QPY")
	FQPYEdge Edge;

	UPROPERTY(BlueprintReadOnly, Category = "QPY")
	bool bActive = false;

	UFUNCTION(BlueprintCallable, Category = "QPY")
	void InitializeEdge(const FQPYEdge& InEdge, const FVector& FromLocation, const FVector& ToLocation);

	/** Ścieżka migracji gatunku (punkty trasy w cm). */
	UFUNCTION(BlueprintCallable, Category = "QPY")
	void InitializePath(const FName& PathId, const TArray<FVector>& WaypointsCm, const FLinearColor& Color);

	UFUNCTION(BlueprintCallable, Category = "QPY")
	void SetQPYActive(bool bInActive, float Signal);

private:
	UPROPERTY(VisibleAnywhere, Category = "QPY|Components")
	TObjectPtr<USplineComponent> Spline;

	UPROPERTY(VisibleAnywhere, Category = "QPY|Components")
	TObjectPtr<UInstancedStaticMeshComponent> Beads;

	UPROPERTY(VisibleAnywhere, Category = "QPY|Components")
	TObjectPtr<UStaticMeshComponent> ArrowHead;

	FLinearColor EdgeColor = FLinearColor(0.2f, 1.0f, 0.9f);

	void BuildSpline(const TArray<FVector>& WorldPoints);
	void RebuildBeads();
	FLinearColor ColorForEdgeType() const;
};
