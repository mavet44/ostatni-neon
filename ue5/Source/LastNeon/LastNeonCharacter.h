#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "LastNeonTypes.h"
#include "LastNeonCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;
class USurvivalComponent;
class UProgressionComponent;
class UFateComponent;
class UInventoryComponent;
class UQuestComponent;
class UCraftingComponent;
class UBuildingComponent;
class UDestructionComponent;
class UWeaponComponent;
class UKarmaComponent;
class UContractComponent;

/**
 * Postać gracza Last Neon.
 * Trzy kamery na jednym przycisku: FPP -> TPP -> izometryczna.
 * Enhanced Input: akcje tworzone w kodzie, klawisze mapowane w konstruktorze.
 */
UCLASS()
class LASTNEON_API ALastNeonCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ALastNeonCharacter();

	virtual void BeginPlay() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void Tick(float DeltaTime) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> FirstPersonCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> IsoBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> IsoCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LastNeon")
	TObjectPtr<USurvivalComponent> SurvivalComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LastNeon")
	TObjectPtr<UProgressionComponent> ProgressionComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LastNeon")
	TObjectPtr<UFateComponent> FateComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LastNeon")
	TObjectPtr<UInventoryComponent> InventoryComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LastNeon")
	TObjectPtr<UQuestComponent> QuestComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LastNeon")
	TObjectPtr<UCraftingComponent> CraftingComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LastNeon")
	TObjectPtr<UBuildingComponent> BuildingComponent;

	/** Broń: crafting, ulepszanie, amunicja, żywioły, trucizny, skradanie. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LastNeon")
	TObjectPtr<UWeaponComponent> WeaponComponent;

	/** Karma NEON-a: czyny wracają w czasie (lustro rdzenia). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LastNeon")
	TObjectPtr<UKarmaComponent> KarmaComponent;

	/** Kariery: łowca nagród i płatny zabójca gildii (kontrakty rdzenia). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LastNeon")
	TObjectPtr<UContractComponent> ContractComponent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement")
	float WalkSpeed = 167.0f; // ok. 6 km/h — obwód świata 30 km = ok. 5 h pieszo

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement")
	float SprintSpeed = 420.0f; // ok. 15 km/h — sprint skraca obejście świata do ok. 2 h

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float MeleeDamage = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float InteractRange = 320.0f;

	UFUNCTION(BlueprintCallable, Category = "Camera")
	void CycleCamera();

	UFUNCTION(BlueprintPure, Category = "Camera")
	ELastNeonCameraMode GetCameraMode() const { return CameraMode; }

	UFUNCTION(BlueprintCallable, Category = "LastNeon")
	void CastSpell();

	UFUNCTION(BlueprintCallable, Category = "LastNeon")
	void EatFood();

protected:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> SprintAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> CameraAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> InteractAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> AttackAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> SpellAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> StealthAction;

	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void StartSprint();
	void StopSprint();
	void Interact();
	void Attack();
	/** Skradanie: wolny ruch, ciche ataki bez świadków (karma i tak zna prawdę). */
	void ToggleStealth();

private:
	void ApplyCameraMode();
	FVector GetCameraForward() const;
	FVector GetCameraRight() const;
	bool TraceForward(FHitResult& OutHit) const;

	/** Zadaje obrażenia zniszczalnemu obiektowi i zgłasza zniszczenie do zadań. */
	void DamageDestructible(UDestructionComponent* Destruction, float Damage, AActor* HitActor);

	/** Zmiana ekwipunku -> postęp zadań zbierania (różnica zasobów). */
	UFUNCTION()
	void HandleInventoryChanged();

	ELastNeonCameraMode CameraMode = ELastNeonCameraMode::ThirdPerson;
	bool bSprinting = false;
	TMap<ELastNeonResource, int32> LastKnownResources;
};
