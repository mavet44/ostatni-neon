#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QPY/QPYTypes.h"
#include "QPYNodeActor.generated.h"

class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class USceneComponent;
class UPointLightComponent;
class UTextRenderComponent;
class UMaterialInterface;

/**
 * Wizualizacja węzła QPY SPATIAL w świecie gry — KOD JAK WZORY ATOMÓW
 * (wizja Wiktora): węzeł jest atomem. Jądro (CoreMesh) pokazuje typ
 * polecenia, orbity elektronów (pierścienie powłok + elektrony)
 * krążą wokół jądra, a półprzezroczysta chmura elektronowa (FieldMesh)
 * pokazuje zasięg reguły. Kształt chmury: kula, walec,
 * prostopadłościan albo korytarz ścieżki. Etykieta (tryb admina)
 * pokazuje nazwę węzła.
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

	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "QPY|Components")
	TObjectPtr<UStaticMeshComponent> CoreMesh;

	UPROPERTY(VisibleAnywhere, Category = "QPY|Components")
	TObjectPtr<UStaticMeshComponent> FieldMesh;

	/** Powłoki elektronowe atomu-węzła (pierścienie orbit). */
	UPROPERTY(VisibleAnywhere, Category = "QPY|Components")
	TArray<TObjectPtr<UStaticMeshComponent>> OrbitRings;

	/** Elektrony na orbitach (instancje małych kul). */
	UPROPERTY(VisibleAnywhere, Category = "QPY|Components")
	TObjectPtr<UInstancedStaticMeshComponent> Electrons;

	UPROPERTY(VisibleAnywhere, Category = "QPY|Components")
	TObjectPtr<UPointLightComponent> GlowLight;

	UPROPERTY(VisibleAnywhere, Category = "QPY|Components")
	TObjectPtr<UTextRenderComponent> Label;

	FLinearColor DomainColor() const;
	void ApplyNodeVisuals();
	/** Buduje orbity i elektrony atomu z FQPYAtomVisual węzła. */
	void BuildAtomVisuals();
	/** Pozycja elektronu na powłoce o czasie OrbitTime. */
	FVector ElectronPosition(int32 Shell, int32 ElectronIndex) const;
	float OrbitTime = 0.0f;
	float FieldBaseScale = 1.0f;
	void ApplyMaterialColor(UStaticMeshComponent* Mesh, UMaterialInterface* Material, const FLinearColor& Color) const;
};
