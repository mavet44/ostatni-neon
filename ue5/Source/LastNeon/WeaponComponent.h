#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WeaponTypes.h"
#include "WeaponComponent.generated.h"

class UInventoryComponent;
class UProgressionComponent;
class USurvivalComponent;
class UCraftingComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWeaponChanged, FName, EquippedWeaponId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnWeaponAttack, AActor*, Target, FWeaponAttackResult, Result);

/**
 * Broń gracza: katalog, crafting i ulepszanie, amunicja, trucizny
 * gildii, efekty żywiołów i ataki. Integracja: klasy postaci (bonus
 * Wojownik/Łowca/Runomanta/Technik, Złomiarz tańszy crafting),
 * hotbar/inwentarz (wybrany slot = wyekwipowana broń), crafting
 * artefaktów (bonus obrażeń z CraftingComponent).
 *
 * Wolność zabijania: TryAttack nie blokuje celów — każdy NPC i każde
 * stworzenie może zginąć. Konsekwencje rozlicza świat (NPCCharacter:
 * czyny zabójstw; NEON: karma i kontrakty). Atak ze skradania bez
 * świadków jest cichy: reputacja NPC się nie zmienia, ale NEON jako
 * karma zna prawdę.
 */
UCLASS(ClassGroup = (LastNeon), meta = (BlueprintSpawnableComponent))
class LASTNEON_API UWeaponComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWeaponComponent();

	/** Katalog broni (crafting i UI). */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	TArray<FWeaponDefinition> GetCatalog() const { return Catalog; }

	UFUNCTION(BlueprintPure, Category = "Weapon")
	bool GetDefinition(FName WeaponId, FWeaponDefinition& OutDefinition) const;

	UFUNCTION(BlueprintPure, Category = "Weapon")
	TArray<FOwnedWeapon> GetOwnedWeapons() const { return OwnedWeapons; }

	/** Czy gracz spełnia wymagania broni (punkty umiejętności/intelektu). */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	bool MeetsRequirements(const FWeaponDefinition& Definition) const;

	/** Crafting broni z zasobów inwentarza (Złomiarz: -25% kosztu złomu). */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	bool CraftWeapon(FName WeaponId);

	/** Ulepszenie: poziom +1 (maks. 5) za złom/odłamki neonu. */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	bool UpgradeWeapon(FName WeaponId);

	/** Nadanie żywiołu broni (ogień/woda/neon) — pył runiczny + odłamek. */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	bool InfuseElement(FName WeaponId, EWeaponElement Element);

	/** Crafting amunicji (strzały/bełty/naboje/ładunki runiczne). */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	bool CraftAmmo(EAmmoType AmmoType, int32 Batches = 1);

	UFUNCTION(BlueprintPure, Category = "Weapon")
	int32 GetAmmoCount(EAmmoType AmmoType) const;

	/** Crafting trucizny gildii (słaba/silna/runiczna). */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	bool CraftPoison(EPoisonType PoisonType);

	/** Zatruwanie wyekwipowanej broni (ładunki trucizny na ostrzu). */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	bool CoatWeaponWithPoison(EPoisonType PoisonType);

	/** Ekwipowanie broni (hotbar: slot = indeks posiadanej broni). */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	bool EquipWeapon(FName WeaponId);

	UFUNCTION(BlueprintPure, Category = "Weapon")
	FName GetEquippedWeaponId() const { return EquippedWeaponId; }

	UFUNCTION(BlueprintPure, Category = "Weapon")
	bool GetEquippedWeapon(FOwnedWeapon& OutWeapon, FWeaponDefinition& OutDefinition) const;

	/** Tryb skradania (kucanie/wolny ruch): ciche ataki bez świadków. */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void SetStealth(bool bNewStealth) { bStealth = bNewStealth; }

	UFUNCTION(BlueprintPure, Category = "Weapon")
	bool IsStealth() const { return bStealth; }

	/**
	 * Atak wyekwipowaną bronią w cel: zasięg, cooldown, amunicja/mana/
	 * energia, obrażenia z bonusami klas i artefaktów, żywioł i trucizna.
	 * Obrażenia idą przez TakeDamage celu (NPC rozlicza czyn zabójstwa).
	 */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	FWeaponAttackResult TryAttack(AActor* Target);

	/** Obrażenia wyekwipowanej broni po bonusach (UI i podgląd). */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	float GetEquippedDamage() const;

	UPROPERTY(BlueprintAssignable, Category = "Weapon")
	FOnWeaponChanged OnWeaponChanged;

	UPROPERTY(BlueprintAssignable, Category = "Weapon")
	FOnWeaponAttack OnWeaponAttack;

	/** Posiadane bronie (zapis gry). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Weapon")
	TArray<FOwnedWeapon> OwnedWeapons;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Weapon")
	FName EquippedWeaponId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Weapon")
	TMap<EAmmoType, int32> AmmoCounts;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Weapon")
	TMap<EPoisonType, int32> PoisonCounts;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	struct FActiveEffect
	{
		TWeakObjectPtr<AActor> Target;
		EWeaponElement Element = EWeaponElement::None;
		EPoisonType Poison = EPoisonType::None;
		float DamagePerSecond = 0.0f;
		float RemainingSeconds = 0.0f;
		float TickAccumulator = 0.0f;
		float OriginalWalkSpeed = 0.0f;
	};

	void BuildCatalog();
	FOwnedWeapon* FindOwned(FName WeaponId);
	const FOwnedWeapon* FindOwned(FName WeaponId) const;
	UInventoryComponent* GetInventory() const;
	UProgressionComponent* GetProgression() const;
	USurvivalComponent* GetSurvival() const;
	UCraftingComponent* GetCrafting() const;
	float GetClassMultiplier(const FWeaponDefinition& Definition) const;
	int32 GetAdjustedCost(ELastNeonResource Resource, int32 BaseCost) const;
	void ApplyElementEffect(AActor* Target, EWeaponElement Element, float BaseDamage);
	void ApplyPoisonEffect(AActor* Target, EPoisonType Poison);
	void TickEffects(float DeltaTime);
	/** Czy atak jest cichy: skradanie i brak świadków w promieniu 30 m. */
	bool IsAttackSilent(AActor* Target) const;

	TArray<FWeaponDefinition> Catalog;
	TArray<FActiveEffect> ActiveEffects;
	float CooldownRemaining = 0.0f;
	bool bStealth = false;
};
