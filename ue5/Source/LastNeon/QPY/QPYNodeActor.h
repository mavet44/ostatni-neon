#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QPY/QPYTypes.h"
#include "QPYNodeActor.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UTextRenderComponent;
class UMaterialInterface;

/**
 * Wizualizacja węzła QPY SPATIAL w świecie gry.
 *
 * Węzeł jest świecącą strukturą geometryczną nad regionem: rdzeń
 * pokazuje typ polecenia, półprzezroczyste pole pokazuje zasięg
 * reguły, a etykieta (tryb admina) nazwę węzła. Kształt pola:
 * kula, walec, prostopadłościan albo korytarz ścieżki.
 *
 * Materiały emissive przypisuje Blueprint BP_QPYNodeActor; bez nich
 * aktor używa podstawowych brył silnika i światła punktowego.
 */
UCLASS()
class LASTNEON_API AQPYNodeActor : public AActor
{
	GENERATED_BODY()

public:
	AQPYNodeActor();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QPY|Visualization")
	TObjectPtr<UMaterialInterface> NodeMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QPY|Visualization")
	TObjectPtr<UMaterialInterface> FieldMaterial;

	UPROPERTY(BlueprintReadOnly, Category = "QPY")
	FQPYNode Node;

	UPROPERTY(BlueprintReadOnly, Category = "QPY")
	bool bActive = false;

	UFUNCTION(BlueprintCallable, Category = "QPY")
	void InitializeNode(const FQPYNode& InNode);

	UFUNCTION(BlueprintCallable, Category = "QPY")
	void SetQPYActive(bool bInActive, float Strength);

	UFUNCTION(BlueprintCallable, Category = "QPY|Admin")
	void SetLabelVisible(bool bVisible);

	UFUNCTION(BlueprintCallable, Category = "QPY")
	void SetFieldVisible(bool bVisible);

private:
	UPROPERTY(VisibleAnywhere, Category = "QPY|Components")
	TObjectPtr<UStaticMeshComponent> CoreMesh;

	UPROPERTY(VisibleAnywhere, Category = "QPY|Components")
	TObjectPtr<UStaticMeshComponent> FieldMesh;

	UPROPERTY(VisibleAnywhere, Category = "QPY|Components")
	TObjectPtr<UPointLightComponent> GlowLight;

	UPROPERTY(VisibleAnywhere, Category = "QPY|Components")
	TObjectPtr<UTextRenderComponent> Label;

	FLinearColor DomainColor() const;
	void ApplyNodeVisuals();
	void ApplyMaterialColor(UStaticMeshComponent* Mesh, UMaterialInterface* Material, const FLinearColor& Color) const;
};
