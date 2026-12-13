#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LastNeonTypes.h"
#include "CraftingTypes.h"
#include "CraftingComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnArtifactCrafted, EArtifactType, Artifact, int32, NewLevel);

/**
 * Crafting artefaktów: receptury z zasobów świata, wymagania punktów
 * rozwoju, ulepszanie przez ponowny crafting. Receptury wymagające
 * 3+ punktów intelektu potrzebują stołu warsztatowego w pobliżu.
 */
UCLASS(ClassGroup = (LastNeon), meta = (BlueprintSpawnableComponent))
class LASTNEON_API UCraftingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCraftingComponent();

	UPROPERTY(BlueprintAssignable, Category = "Crafting")
	FOnArtifactCrafted OnArtifactCrafted;

	/** Promień, w którym stół warsztatowy umożliwia zaawansowany crafting. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crafting")
	float WorkbenchRadius = 400.0f;

	UFUNCTION(BlueprintPure, Category = "Crafting")
	TArray<FCraftingRecipe> GetRecipes() const;

	UFUNCTION(BlueprintPure, Category = "Crafting")
	bool GetRecipe(FName RecipeId, FCraftingRecipe& OutRecipe) const;

	/** Czy gracz spełnia wszystkie warunki receptury (zasoby, punkty, warsztat). */
	UFUNCTION(BlueprintPure, Category = "Crafting")
	bool CanCraft(FName RecipeId) const;

	/** Wytwarza artefakt albo podnosi jego poziom; zużywa składniki. */
	UFUNCTION(BlueprintCallable, Category = "Crafting")
	bool Craft(FName RecipeId);

	UFUNCTION(BlueprintPure, Category = "Crafting")
	TArray<FOwnedArtifact> GetOwnedArtifacts() const { return OwnedArtifacts; }

	/** Poziom artefaktu (0 = brak). */
	UFUNCTION(BlueprintPure, Category = "Crafting")
	int32 GetArtifactLevel(EArtifactType Type) const;

	/** Bonus obrażeń wręcz z Neonowego ostrza (+10 / poziom). */
	UFUNCTION(BlueprintPure, Category = "Crafting")
	float GetMeleeDamageBonus() const;

	/** Bonus mocy magii z amuletów runicznych. */
	UFUNCTION(BlueprintPure, Category = "Crafting")
	float GetMagicBonus() const;

	/** Bonus promienia światła (latarnia, amulety) — odstrasza nocne stworzenia. */
	UFUNCTION(BlueprintPure, Category = "Crafting")
	float GetLightRadiusBonus() const;

	/** Bonus obrony z Runicznej tarczy (+5 / poziom). */
	UFUNCTION(BlueprintPure, Category = "Crafting")
	float GetDefenseBonus() const;

	/** Czy w promieniu jest stół warsztatowy (Workbench). */
	UFUNCTION(BlueprintPure, Category = "Crafting")
	bool HasWorkbenchNearby() const;

	/** Odtwarza artefakty po wczytaniu zapisu. */
	UFUNCTION(BlueprintCallable, Category = "Crafting")
	void RestoreArtifacts(const TArray<FOwnedArtifact>& SavedArtifacts) { OwnedArtifacts = SavedArtifacts; }

private:
	void BuildCatalog();
	bool HasIngredients(const FCraftingRecipe& Recipe) const;
	bool MeetsPointRequirements(const FCraftingRecipe& Recipe) const;

	UPROPERTY(SaveGame, Category = "Crafting")
	TArray<FCraftingRecipe> Recipes;

	UPROPERTY(SaveGame, Category = "Crafting")
	TArray<FOwnedArtifact> OwnedArtifacts;
};
