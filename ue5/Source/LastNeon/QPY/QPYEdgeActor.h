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
 * Wizualizacja krawędzi QPY SPATIAL — wiązanie molekularne między
 * atomami-węzłami programu NEON-a (kod jak wzory atomów).
 *
 * Krawędź jest wiązaniem: spline prowadzi sygnał przez przestrzeń
 * świata, a koraliki-elektrony płyną do węzła docelowego. Rząd
 * wiązania zależy od typu krawędzi: pojedyncze (dane), podwójne
 * (decyzje) albo potrójne (wyzwolenie/wymaganie) — linie koralików
 * układają się równolegle jak kreski wiązania chemicznego.
 * Ścieżki migracji używają tego samego aktora z punktami trasy.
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

	/** Rząd wiązania molekularnego tej krawędzi. */
	UFUNCTION(BlueprintPure, Category = "QPY")
	EAtomBondOrder GetBondOrder() const { return GetBondOrderForEdgeType(Edge.Type); }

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
