#include "CraftingComponent.h"
#include "InventoryComponent.h"
#include "ProgressionComponent.h"
#include "QuestComponent.h"
#include "BuildingPieceActor.h"
#include "BuildingTypes.h"
#include "EngineUtils.h"

UCraftingComponent::UCraftingComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	BuildCatalog();
}

void UCraftingComponent::BuildCatalog()
{
	auto AddRecipe = [this](const TCHAR* Id, EArtifactType Result, int32 IntellectReq, int32 SkillReq,
		TMap<ELastNeonResource, int32> Ingredients)
	{
		FCraftingRecipe Recipe;
		Recipe.RecipeId = FName(Id);
		Recipe.DisplayName = GetArtifactDisplayName(Result);
		Recipe.ResultArtifact = Result;
		Recipe.RequiredIntellectPoints = IntellectReq;
		Recipe.RequiredSkillPoints = SkillReq;
		Recipe.Ingredients = Ingredients;
		Recipes.Add(Recipe);
	};

	AddRecipe(TEXT("Recipe_NeonBlade"), EArtifactType::NeonBlade, 0, 1,
		{ { ELastNeonResource::Scrap, 5 }, { ELastNeonResource::NeonShard, 2 } });
	AddRecipe(TEXT("Recipe_RuneShield"), EArtifactType::RuneShield, 0, 2,
		{ { ELastNeonResource::Stone, 4 }, { ELastNeonResource::RuneDust, 3 } });
	AddRecipe(TEXT("Recipe_LightCharm"), EArtifactType::LightCharm, 1, 0,
		{ { ELastNeonResource::NeonShard, 2 }, { ELastNeonResource::RuneDust, 1 } });
	AddRecipe(TEXT("Recipe_SurvivalKit"), EArtifactType::SurvivalKit, 0, 0,
		{ { ELastNeonResource::Wood, 3 }, { ELastNeonResource::Food, 2 }, { ELastNeonResource::Medicine, 1 } });
	AddRecipe(TEXT("Recipe_NeonLantern"), EArtifactType::NeonLantern, 2, 0,
		{ { ELastNeonResource::Scrap, 3 }, { ELastNeonResource::NeonShard, 3 } });
	AddRecipe(TEXT("Recipe_RuneAmulet"), EArtifactType::RuneAmulet, 3, 0,
		{ { ELastNeonResource::RuneDust, 5 }, { ELastNeonResource::NeonShard, 2 } });
}

TArray<FCraftingRecipe> UCraftingComponent::GetRecipes() const
{
	return Recipes;
}

bool UCraftingComponent::GetRecipe(FName RecipeId, FCraftingRecipe& OutRecipe) const
{
	for (const FCraftingRecipe& Recipe : Recipes)
	{
		if (Recipe.RecipeId == RecipeId)
		{
			OutRecipe = Recipe;
			return true;
		}
	}
	return false;
}

bool UCraftingComponent::HasIngredients(const FCraftingRecipe& Recipe) const
{
	AActor* Owner = GetOwner();
	UInventoryComponent* Inventory = Owner ? Owner->FindComponentByClass<UInventoryComponent>() : nullptr;
	if (!Inventory)
	{
		return false;
	}
	for (const TPair<ELastNeonResource, int32>& Ingredient : Recipe.Ingredients)
	{
		if (Inventory->GetResourceCount(Ingredient.Key) < Ingredient.Value)
		{
			return false;
		}
	}
	return true;
}

bool UCraftingComponent::MeetsPointRequirements(const FCraftingRecipe& Recipe) const
{
	AActor* Owner = GetOwner();
	UProgressionComponent* Progression = Owner ? Owner->FindComponentByClass<UProgressionComponent>() : nullptr;
	if (!Progression)
	{
		return false;
	}
	return Progression->GetTotalIntellectPointsSpent() >= Recipe.RequiredIntellectPoints
		&& Progression->GetTotalSkillPointsSpent() >= Recipe.RequiredSkillPoints;
}

bool UCraftingComponent::HasWorkbenchNearby() const
{
	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	if (!World || !Owner)
	{
		return false;
	}
	const FVector OwnerLocation = Owner->GetActorLocation();
	for (TActorIterator<ABuildingPieceActor> It(World); It; ++It)
	{
		if (It->GetPieceType() == EBuildingPiece::Workbench
			&& FVector::Dist(It->GetActorLocation(), OwnerLocation) <= WorkbenchRadius)
		{
			return true;
		}
	}
	return false;
}

bool UCraftingComponent::CanCraft(FName RecipeId) const
{
	FCraftingRecipe Recipe;
	if (!GetRecipe(RecipeId, Recipe))
	{
		return false;
	}
	if (!HasIngredients(Recipe) || !MeetsPointRequirements(Recipe))
	{
		return false;
	}
	// Zaawansowana magia runiczna wymaga stołu warsztatowego.
	if (Recipe.RequiredIntellectPoints >= 3 && !HasWorkbenchNearby())
	{
		return false;
	}
	return true;
}

bool UCraftingComponent::Craft(FName RecipeId)
{
	FCraftingRecipe Recipe;
	if (!GetRecipe(RecipeId, Recipe) || !CanCraft(RecipeId))
	{
		return false;
	}

	AActor* Owner = GetOwner();
	UInventoryComponent* Inventory = Owner ? Owner->FindComponentByClass<UInventoryComponent>() : nullptr;
	if (!Inventory)
	{
		return false;
	}

	// CanCraft już zweryfikował składniki — konsumpcja nie może się nie udać,
	// ale sprawdzamy wynik, żeby nie tworzyć artefaktu "za darmo".
	for (const TPair<ELastNeonResource, int32>& Ingredient : Recipe.Ingredients)
	{
		if (!Inventory->ConsumeResource(Ingredient.Key, Ingredient.Value))
		{
			return false;
		}
	}

	// Ponowny crafting tego samego artefaktu = ulepszenie o poziom.
	int32 NewLevel = 1;
	bool bFound = false;
	for (FOwnedArtifact& Owned : OwnedArtifacts)
	{
		if (Owned.Type == Recipe.ResultArtifact)
		{
			Owned.Level++;
			NewLevel = Owned.Level;
			bFound = true;
			break;
		}
	}
	if (!bFound)
	{
		FOwnedArtifact NewArtifact;
		NewArtifact.Type = Recipe.ResultArtifact;
		NewArtifact.Level = 1;
		OwnedArtifacts.Add(NewArtifact);
	}

	if (UQuestComponent* Quests = Owner->FindComponentByClass<UQuestComponent>())
	{
		Quests->NotifyArtifactCrafted(GetArtifactQuestName(Recipe.ResultArtifact));
	}

	OnArtifactCrafted.Broadcast(Recipe.ResultArtifact, NewLevel);
	return true;
}

int32 UCraftingComponent::GetArtifactLevel(EArtifactType Type) const
{
	for (const FOwnedArtifact& Owned : OwnedArtifacts)
	{
		if (Owned.Type == Type)
		{
			return Owned.Level;
		}
	}
	return 0;
}

float UCraftingComponent::GetMeleeDamageBonus() const
{
	return GetArtifactLevel(EArtifactType::NeonBlade) * 10.0f;
}

float UCraftingComponent::GetMagicBonus() const
{
	return GetArtifactLevel(EArtifactType::RuneAmulet) * 5.0f
		+ GetArtifactLevel(EArtifactType::LightCharm) * 2.0f;
}

float UCraftingComponent::GetLightRadiusBonus() const
{
	return GetArtifactLevel(EArtifactType::NeonLantern) * 300.0f
		+ GetArtifactLevel(EArtifactType::RuneAmulet) * 100.0f
		+ GetArtifactLevel(EArtifactType::LightCharm) * 50.0f;
}

float UCraftingComponent::GetDefenseBonus() const
{
	return GetArtifactLevel(EArtifactType::RuneShield) * 5.0f;
}
