#include "WeaponComponent.h"

#include "CraftingComponent.h"
#include "DestructionComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "ProgressionComponent.h"
#include "SurvivalComponent.h"

UWeaponComponent::UWeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	BuildCatalog();
	AmmoCounts.Add(EAmmoType::Arrow, 12);
	AmmoCounts.Add(EAmmoType::Bolt, 8);
	AmmoCounts.Add(EAmmoType::Bullet, 6);
	AmmoCounts.Add(EAmmoType::RuneCharge, 10);
}

void UWeaponComponent::BeginPlay()
{
	Super::BeginPlay();
	// Broń startowa: maczeta złomiarza — każdy gracz może bronić się od zera.
	if (OwnedWeapons.IsEmpty())
	{
		FOwnedWeapon Starter;
		Starter.WeaponId = FName(TEXT("Machete"));
		OwnedWeapons.Add(Starter);
		EquippedWeaponId = Starter.WeaponId;
	}
}

void UWeaponComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	CooldownRemaining = FMath::Max(0.0f, CooldownRemaining - DeltaTime);
	TickEffects(DeltaTime);
}

void UWeaponComponent::BuildCatalog()
{
	auto Add = [this](const TCHAR* Id, const TCHAR* Name, EWeaponCategory Category, EWeaponKind Kind,
		float Damage, float Range, float Cooldown, EAmmoType Ammo, float Energy, float Mana,
		int32 Skill, int32 Intellect, const TMap<ELastNeonResource, int32>& Cost)
	{
		FWeaponDefinition Definition;
		Definition.WeaponId = FName(Id);
		Definition.DisplayName = Name;
		Definition.Category = Category;
		Definition.Kind = Kind;
		Definition.BaseDamage = Damage;
		Definition.RangeCm = Range;
		Definition.CooldownSeconds = Cooldown;
		Definition.AmmoType = Ammo;
		Definition.EnergyCost = Energy;
		Definition.ManaCost = Mana;
		Definition.RequiredSkillPoints = Skill;
		Definition.RequiredIntellectPoints = Intellect;
		Definition.CraftCost = Cost;
		Catalog.Add(Definition);
	};

	// Broń biała
	Add(TEXT("Machete"), TEXT("Maczeta złomiarza"), EWeaponCategory::Melee, EWeaponKind::Machete,
		11.0f, 230.0f, 0.5f, EAmmoType::None, 3.0f, 0.0f, 0, 0,
		{ { ELastNeonResource::Scrap, 4 }, { ELastNeonResource::Wood, 2 } });
	Add(TEXT("Sword"), TEXT("Miecz ruin"), EWeaponCategory::Melee, EWeaponKind::Sword,
		16.0f, 240.0f, 0.6f, EAmmoType::None, 4.0f, 0.0f, 2, 0,
		{ { ELastNeonResource::Scrap, 8 }, { ELastNeonResource::Stone, 2 } });
	Add(TEXT("Axe"), TEXT("Topór bojowy"), EWeaponCategory::Melee, EWeaponKind::Axe,
		22.0f, 220.0f, 0.9f, EAmmoType::None, 6.0f, 0.0f, 4, 0,
		{ { ELastNeonResource::Scrap, 10 }, { ELastNeonResource::Wood, 3 } });
	Add(TEXT("Spear"), TEXT("Włócznia myśliwska"), EWeaponCategory::Melee, EWeaponKind::Spear,
		15.0f, 320.0f, 0.7f, EAmmoType::None, 4.0f, 0.0f, 3, 0,
		{ { ELastNeonResource::Wood, 5 }, { ELastNeonResource::Stone, 3 } });
	Add(TEXT("NeonBlade"), TEXT("Neonowe ostrze"), EWeaponCategory::Melee, EWeaponKind::NeonBlade,
		26.0f, 250.0f, 0.55f, EAmmoType::RuneCharge, 4.0f, 3.0f, 6, 4,
		{ { ELastNeonResource::Scrap, 8 }, { ELastNeonResource::NeonShard, 4 }, { ELastNeonResource::RuneDust, 3 } });

	// Broń dystansowa
	Add(TEXT("Bow"), TEXT("Łuk myśliwski"), EWeaponCategory::Ranged, EWeaponKind::Bow,
		14.0f, 2600.0f, 0.9f, EAmmoType::Arrow, 3.0f, 0.0f, 2, 0,
		{ { ELastNeonResource::Wood, 6 }, { ELastNeonResource::Stone, 2 } });
	Add(TEXT("Crossbow"), TEXT("Kusza ruin"), EWeaponCategory::Ranged, EWeaponKind::Crossbow,
		24.0f, 3200.0f, 1.6f, EAmmoType::Bolt, 4.0f, 0.0f, 5, 0,
		{ { ELastNeonResource::Scrap, 9 }, { ELastNeonResource::Wood, 4 } });
	Add(TEXT("Pistol"), TEXT("Pistolet postapo"), EWeaponCategory::Ranged, EWeaponKind::Pistol,
		20.0f, 2400.0f, 0.45f, EAmmoType::Bullet, 2.0f, 0.0f, 4, 0,
		{ { ELastNeonResource::Scrap, 12 }, { ELastNeonResource::NeonShard, 1 } });
	Add(TEXT("Rifle"), TEXT("Karabin postapo"), EWeaponCategory::Ranged, EWeaponKind::Rifle,
		34.0f, 4200.0f, 1.1f, EAmmoType::Bullet, 3.0f, 0.0f, 7, 0,
		{ { ELastNeonResource::Scrap, 16 }, { ELastNeonResource::NeonShard, 2 } });
	Add(TEXT("Shotgun"), TEXT("Strzelba postapo"), EWeaponCategory::Ranged, EWeaponKind::Shotgun,
		42.0f, 1200.0f, 1.3f, EAmmoType::Bullet, 4.0f, 0.0f, 6, 0,
		{ { ELastNeonResource::Scrap, 14 }, { ELastNeonResource::Wood, 3 } });

	// Broń magiczna / runy
	Add(TEXT("RuneWand"), TEXT("Różdżka runiczna"), EWeaponCategory::Magic, EWeaponKind::RuneWand,
		17.0f, 2200.0f, 0.7f, EAmmoType::RuneCharge, 1.0f, 8.0f, 0, 3,
		{ { ELastNeonResource::Wood, 3 }, { ELastNeonResource::RuneDust, 4 } });
	Add(TEXT("RuneStaff"), TEXT("Laska runiczna"), EWeaponCategory::Magic, EWeaponKind::RuneStaff,
		30.0f, 3000.0f, 1.2f, EAmmoType::RuneCharge, 2.0f, 14.0f, 0, 6,
		{ { ELastNeonResource::Wood, 5 }, { ELastNeonResource::RuneDust, 7 }, { ELastNeonResource::NeonShard, 2 } });
}

bool UWeaponComponent::GetDefinition(FName WeaponId, FWeaponDefinition& OutDefinition) const
{
	for (const FWeaponDefinition& Definition : Catalog)
	{
		if (Definition.WeaponId == WeaponId)
		{
			OutDefinition = Definition;
			return true;
		}
	}
	return false;
}

FOwnedWeapon* UWeaponComponent::FindOwned(FName WeaponId)
{
	for (FOwnedWeapon& Owned : OwnedWeapons)
	{
		if (Owned.WeaponId == WeaponId)
		{
			return &Owned;
		}
	}
	return nullptr;
}

const FOwnedWeapon* UWeaponComponent::FindOwned(FName WeaponId) const
{
	for (const FOwnedWeapon& Owned : OwnedWeapons)
	{
		if (Owned.WeaponId == WeaponId)
		{
			return &Owned;
		}
	}
	return nullptr;
}

UInventoryComponent* UWeaponComponent::GetInventory() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<UInventoryComponent>() : nullptr;
}

UProgressionComponent* UWeaponComponent::GetProgression() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<UProgressionComponent>() : nullptr;
}

USurvivalComponent* UWeaponComponent::GetSurvival() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<USurvivalComponent>() : nullptr;
}

UCraftingComponent* UWeaponComponent::GetCrafting() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<UCraftingComponent>() : nullptr;
}

bool UWeaponComponent::MeetsRequirements(const FWeaponDefinition& Definition) const
{
	const UProgressionComponent* Progression = GetProgression();
	if (!Progression)
	{
		return true;
	}
	return Progression->GetTotalSkillPointsSpent() >= Definition.RequiredSkillPoints
		&& Progression->GetTotalIntellectPointsSpent() >= Definition.RequiredIntellectPoints;
}

int32 UWeaponComponent::GetAdjustedCost(ELastNeonResource Resource, int32 BaseCost) const
{
	// Złomiarz: tańszy crafting ze złomu (klasa przetrwania w ruinach).
	const UProgressionComponent* Progression = GetProgression();
	if (Progression && Resource == ELastNeonResource::Scrap
		&& (Progression->PrimaryClass == ELastNeonClass::Zlomiarz
			|| Progression->SecondaryClass == ELastNeonClass::Zlomiarz))
	{
		return FMath::Max(1, FMath::RoundToInt(BaseCost * 0.75f));
	}
	return BaseCost;
}

bool UWeaponComponent::CraftWeapon(FName WeaponId)
{
	FWeaponDefinition Definition;
	UInventoryComponent* Inventory = GetInventory();
	if (!GetDefinition(WeaponId, Definition) || !Inventory || FindOwned(WeaponId))
	{
		return false;
	}
	if (!MeetsRequirements(Definition))
	{
		return false;
	}
	for (const TPair<ELastNeonResource, int32>& Cost : Definition.CraftCost)
	{
		if (Inventory->GetResourceCount(Cost.Key) < GetAdjustedCost(Cost.Key, Cost.Value))
		{
			return false;
		}
	}
	for (const TPair<ELastNeonResource, int32>& Cost : Definition.CraftCost)
	{
		Inventory->ConsumeResource(Cost.Key, GetAdjustedCost(Cost.Key, Cost.Value));
	}
	FOwnedWeapon Owned;
	Owned.WeaponId = WeaponId;
	OwnedWeapons.Add(Owned);
	if (EquippedWeaponId == NAME_None)
	{
		EquipWeapon(WeaponId);
	}
	return true;
}

bool UWeaponComponent::UpgradeWeapon(FName WeaponId)
{
	FOwnedWeapon* Owned = FindOwned(WeaponId);
	UInventoryComponent* Inventory = GetInventory();
	if (!Owned || !Inventory || Owned->UpgradeLevel >= 5)
	{
		return false;
	}
	const int32 ScrapCost = GetAdjustedCost(ELastNeonResource::Scrap, 6 + Owned->UpgradeLevel * 4);
	const int32 ShardCost = 1 + Owned->UpgradeLevel / 2;
	if (Inventory->GetResourceCount(ELastNeonResource::Scrap) < ScrapCost
		|| Inventory->GetResourceCount(ELastNeonResource::NeonShard) < ShardCost)
	{
		return false;
	}
	Inventory->ConsumeResource(ELastNeonResource::Scrap, ScrapCost);
	Inventory->ConsumeResource(ELastNeonResource::NeonShard, ShardCost);
	Owned->UpgradeLevel += 1;
	OnWeaponChanged.Broadcast(EquippedWeaponId);
	return true;
}

bool UWeaponComponent::InfuseElement(FName WeaponId, EWeaponElement Element)
{
	FOwnedWeapon* Owned = FindOwned(WeaponId);
	UInventoryComponent* Inventory = GetInventory();
	if (!Owned || !Inventory || Element == EWeaponElement::None)
	{
		return false;
	}
	if (Inventory->GetResourceCount(ELastNeonResource::RuneDust) < 3
		|| Inventory->GetResourceCount(ELastNeonResource::NeonShard) < 1)
	{
		return false;
	}
	Inventory->ConsumeResource(ELastNeonResource::RuneDust, 3);
	Inventory->ConsumeResource(ELastNeonResource::NeonShard, 1);
	Owned->Element = Element;
	OnWeaponChanged.Broadcast(EquippedWeaponId);
	return true;
}

bool UWeaponComponent::CraftAmmo(EAmmoType AmmoType, int32 Batches)
{
	UInventoryComponent* Inventory = GetInventory();
	if (!Inventory || AmmoType == EAmmoType::None || Batches <= 0)
	{
		return false;
	}
	int32 YieldPerBatch = 6;
	TMap<ELastNeonResource, int32> Cost;
	switch (AmmoType)
	{
	case EAmmoType::Arrow:
		YieldPerBatch = 8;
		Cost = { { ELastNeonResource::Wood, 2 }, { ELastNeonResource::Stone, 1 } };
		break;
	case EAmmoType::Bolt:
		YieldPerBatch = 6;
		Cost = { { ELastNeonResource::Scrap, 2 }, { ELastNeonResource::Wood, 1 } };
		break;
	case EAmmoType::Bullet:
		YieldPerBatch = 6;
		Cost = { { ELastNeonResource::Scrap, 3 }, { ELastNeonResource::NeonShard, 1 } };
		break;
	case EAmmoType::RuneCharge:
		YieldPerBatch = 5;
		Cost = { { ELastNeonResource::RuneDust, 2 } };
		break;
	default:
		return false;
	}
	for (const TPair<ELastNeonResource, int32>& Entry : Cost)
	{
		if (Inventory->GetResourceCount(Entry.Key) < GetAdjustedCost(Entry.Key, Entry.Value * Batches))
		{
			return false;
		}
	}
	for (const TPair<ELastNeonResource, int32>& Entry : Cost)
	{
		Inventory->ConsumeResource(Entry.Key, GetAdjustedCost(Entry.Key, Entry.Value * Batches));
	}
	AmmoCounts.FindOrAdd(AmmoType) += YieldPerBatch * Batches;
	return true;
}

int32 UWeaponComponent::GetAmmoCount(EAmmoType AmmoType) const
{
	const int32* Count = AmmoCounts.Find(AmmoType);
	return Count ? *Count : 0;
}

bool UWeaponComponent::CraftPoison(EPoisonType PoisonType)
{
	UInventoryComponent* Inventory = GetInventory();
	if (!Inventory || PoisonType == EPoisonType::None)
	{
		return false;
	}
	TMap<ELastNeonResource, int32> Cost;
	switch (PoisonType)
	{
	case EPoisonType::Weak:
		Cost = { { ELastNeonResource::Food, 2 } };
		break;
	case EPoisonType::Strong:
		Cost = { { ELastNeonResource::Food, 3 }, { ELastNeonResource::Medicine, 1 } };
		break;
	case EPoisonType::RunePoison:
		Cost = { { ELastNeonResource::RuneDust, 3 }, { ELastNeonResource::Medicine, 1 } };
		break;
	default:
		return false;
	}
	for (const TPair<ELastNeonResource, int32>& Entry : Cost)
	{
		if (Inventory->GetResourceCount(Entry.Key) < Entry.Value)
		{
			return false;
		}
	}
	for (const TPair<ELastNeonResource, int32>& Entry : Cost)
	{
		Inventory->ConsumeResource(Entry.Key, Entry.Value);
	}
	PoisonCounts.FindOrAdd(PoisonType) += 1;
	return true;
}

bool UWeaponComponent::CoatWeaponWithPoison(EPoisonType PoisonType)
{
	FOwnedWeapon* Owned = FindOwned(EquippedWeaponId);
	const int32* Count = PoisonCounts.Find(PoisonType);
	if (!Owned || !Count || *Count <= 0)
	{
		return false;
	}
	PoisonCounts[PoisonType] = *Count - 1;
	Owned->PoisonType = PoisonType;
	Owned->PoisonCharges = PoisonType == EPoisonType::RunePoison ? 5 : 3;
	return true;
}

bool UWeaponComponent::EquipWeapon(FName WeaponId)
{
	if (!FindOwned(WeaponId))
	{
		return false;
	}
	EquippedWeaponId = WeaponId;
	OnWeaponChanged.Broadcast(EquippedWeaponId);
	return true;
}

bool UWeaponComponent::GetEquippedWeapon(FOwnedWeapon& OutWeapon, FWeaponDefinition& OutDefinition) const
{
	const FOwnedWeapon* Owned = FindOwned(EquippedWeaponId);
	return Owned && GetDefinition(EquippedWeaponId, OutDefinition) && (OutWeapon = *Owned, true);
}

float UWeaponComponent::GetClassMultiplier(const FWeaponDefinition& Definition) const
{
	const UProgressionComponent* Progression = GetProgression();
	if (!Progression)
	{
		return 1.0f;
	}
	float Multiplier = Definition.Category == EWeaponCategory::Magic
		? Progression->GetMagicPowerMultiplier()
		: Progression->GetPhysicalPowerMultiplier();
	auto HasClass = [Progression](ELastNeonClass Class)
	{
		return Progression->PrimaryClass == Class || Progression->SecondaryClass == Class;
	};
	if (Definition.Category == EWeaponCategory::Melee && HasClass(ELastNeonClass::Wojownik))
	{
		Multiplier *= 1.25f;
	}
	if (Definition.Category == EWeaponCategory::Ranged && HasClass(ELastNeonClass::Lowca))
	{
		Multiplier *= 1.25f;
	}
	if (Definition.Category == EWeaponCategory::Magic && HasClass(ELastNeonClass::Runomanta))
	{
		Multiplier *= 1.3f;
	}
	if ((Definition.Kind == EWeaponKind::Pistol || Definition.Kind == EWeaponKind::Rifle
			|| Definition.Kind == EWeaponKind::Shotgun) && HasClass(ELastNeonClass::Technik))
	{
		Multiplier *= 1.2f;
	}
	return Multiplier;
}

float UWeaponComponent::GetEquippedDamage() const
{
	FOwnedWeapon Owned;
	FWeaponDefinition Definition;
	if (!GetEquippedWeapon(Owned, Definition))
	{
		return 0.0f;
	}
	float Damage = Definition.BaseDamage * (1.0f + 0.12f * Owned.UpgradeLevel) * GetClassMultiplier(Definition);
	// Crafting artefaktów dokłada bonus obrażeń (integracja z artefaktami).
	if (const UCraftingComponent* Crafting = GetCrafting())
	{
		Damage += Definition.Category == EWeaponCategory::Magic
			? Crafting->GetMagicBonus()
			: Crafting->GetMeleeDamageBonus();
	}
	return Damage;
}

bool UWeaponComponent::IsAttackSilent(AActor* Target) const
{
	if (!bStealth || !Target || !GetOwner())
	{
		return false;
	}
	// Cicho = skradanie i żaden inny NPC w promieniu 30 m nie widzi ataku.
	// NEON jako karma zna prawdę mimo ciszy (rozlicza rdzeń, nie plotka).
	TArray<AActor*> Nearby;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), ACharacter::StaticClass(), Nearby);
	for (AActor* Actor : Nearby)
	{
		if (Actor == Target || Actor == GetOwner())
		{
			continue;
		}
		if (FVector::Dist(Actor->GetActorLocation(), Target->GetActorLocation()) <= 3000.0f)
		{
			return false;
		}
	}
	return true;
}

FWeaponAttackResult UWeaponComponent::TryAttack(AActor* Target)
{
	FWeaponAttackResult Result;
	FOwnedWeapon* Owned = FindOwned(EquippedWeaponId);
	FWeaponDefinition Definition;
	if (!Owned || !GetDefinition(EquippedWeaponId, Definition) || !Target || !GetOwner())
	{
		Result.FailReason = TEXT("Brak broni albo celu");
		return Result;
	}
	if (CooldownRemaining > 0.0f)
	{
		Result.FailReason = TEXT("Broń jeszcze się ładuje");
		return Result;
	}
	const float Distance = FVector::Dist(GetOwner()->GetActorLocation(), Target->GetActorLocation());
	if (Distance > Definition.RangeCm)
	{
		Result.FailReason = TEXT("Cel poza zasięgiem broni");
		return Result;
	}
	if (Definition.AmmoType != EAmmoType::None && GetAmmoCount(Definition.AmmoType) <= 0)
	{
		Result.FailReason = FString::Printf(TEXT("Brak amunicji: %s"), *GetAmmoDisplayName(Definition.AmmoType));
		return Result;
	}
	if (USurvivalComponent* Survival = GetSurvival())
	{
		if (Definition.EnergyCost > 0.0f && !Survival->SpendEnergy(Definition.EnergyCost))
		{
			Result.FailReason = TEXT("Za mało energii");
			return Result;
		}
		if (Definition.ManaCost > 0.0f && !Survival->SpendMana(Definition.ManaCost))
		{
			Result.FailReason = TEXT("Za mało many");
			return Result;
		}
	}

	if (Definition.AmmoType != EAmmoType::None)
	{
		AmmoCounts[Definition.AmmoType] = GetAmmoCount(Definition.AmmoType) - 1;
	}
	CooldownRemaining = Definition.CooldownSeconds;

	const bool bSilent = IsAttackSilent(Target);
	Result.bSilent = bSilent;
	// Atak ze skradania: premia obrażeń, brak alarmu świadków.
	const float Damage = GetEquippedDamage() * (bSilent ? 1.5f : 1.0f);
	Result.DamageDealt = Damage;
	Result.ElementApplied = Owned->Element;

	// Obrażenia: destrukcja osobno; istoty przez TakeDamage (NPC rozlicza
	// czyn zabójstwa, stworzenie ginie bez blokad — wolność zabijania).
	if (UDestructionComponent* Destruction = Target->FindComponentByClass<UDestructionComponent>())
	{
		Destruction->ApplyDestructionDamage(Damage, GetOwner());
		Result.bHit = true;
	}
	else
	{
		AController* InstigatorController = nullptr;
		if (const APawn* OwnerPawn = Cast<APawn>(GetOwner()))
		{
			InstigatorController = OwnerPawn->GetController();
		}
		const float Applied = Target->TakeDamage(Damage, FDamageEvent(), InstigatorController, GetOwner());
		Result.bHit = Applied > 0.0f;
		if (USurvivalComponent* TargetSurvival = Target->FindComponentByClass<USurvivalComponent>())
		{
			Result.bTargetKilled = !TargetSurvival->IsAlive();
		}
	}

	if (Result.bHit)
	{
		ApplyElementEffect(Target, Owned->Element, Damage);
		if (Owned->PoisonCharges > 0)
		{
			ApplyPoisonEffect(Target, Owned->PoisonType);
			Result.bPoisonApplied = true;
			Owned->PoisonCharges -= 1;
			if (Owned->PoisonCharges <= 0)
			{
				Owned->PoisonType = EPoisonType::None;
			}
		}
	}
	OnWeaponAttack.Broadcast(Target, Result);
	return Result;
}

void UWeaponComponent::ApplyElementEffect(AActor* Target, EWeaponElement Element, float BaseDamage)
{
	if (!Target || Element == EWeaponElement::None)
	{
		return;
	}
	FActiveEffect Effect;
	Effect.Target = Target;
	Effect.Element = Element;
	switch (Element)
	{
	case EWeaponElement::Fire:
		// Ogień: palenie w czasie (deszcz świata gasi słabszy ogień — pogoda w WeatherSubsystem).
		Effect.DamagePerSecond = BaseDamage * 0.18f;
		Effect.RemainingSeconds = 4.0f;
		break;
	case EWeaponElement::Water:
		// Woda: spowolnienie i zmoczenie celu (zimno rozlicza Survival gracza/NPC).
		Effect.DamagePerSecond = BaseDamage * 0.05f;
		Effect.RemainingSeconds = 3.0f;
		if (ACharacter* Character = Cast<ACharacter>(Target))
		{
			if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
			{
				Effect.OriginalWalkSpeed = Movement->MaxWalkSpeed;
				Movement->MaxWalkSpeed *= 0.55f;
			}
		}
		break;
	case EWeaponElement::Neon:
		// Neon: łańcuch energii — obrażenia w czasie + zwrot many atakującemu.
		Effect.DamagePerSecond = BaseDamage * 0.12f;
		Effect.RemainingSeconds = 3.0f;
		if (USurvivalComponent* Survival = GetSurvival())
		{
			Survival->Mana = FMath::Min(Survival->MaxMana, Survival->Mana + 4.0f);
		}
		break;
	default:
		return;
	}
	ActiveEffects.Add(Effect);
}

void UWeaponComponent::ApplyPoisonEffect(AActor* Target, EPoisonType Poison)
{
	if (!Target || Poison == EPoisonType::None)
	{
		return;
	}
	FActiveEffect Effect;
	Effect.Target = Target;
	Effect.Poison = Poison;
	switch (Poison)
	{
	case EPoisonType::Weak:
		Effect.DamagePerSecond = 2.5f;
		Effect.RemainingSeconds = 6.0f;
		break;
	case EPoisonType::Strong:
		Effect.DamagePerSecond = 5.0f;
		Effect.RemainingSeconds = 8.0f;
		break;
	case EPoisonType::RunePoison:
		Effect.DamagePerSecond = 7.0f;
		Effect.RemainingSeconds = 10.0f;
		break;
	default:
		return;
	}
	ActiveEffects.Add(Effect);
}

void UWeaponComponent::TickEffects(float DeltaTime)
{
	for (int32 Index = ActiveEffects.Num() - 1; Index >= 0; --Index)
	{
		FActiveEffect& Effect = ActiveEffects[Index];
		AActor* Target = Effect.Target.Get();
		Effect.RemainingSeconds -= DeltaTime;
		Effect.TickAccumulator += DeltaTime;
		if (Target && Effect.TickAccumulator >= 1.0f)
		{
			Effect.TickAccumulator = 0.0f;
			AController* InstigatorController = nullptr;
			if (const APawn* OwnerPawn = Cast<APawn>(GetOwner()))
			{
				InstigatorController = OwnerPawn->GetController();
			}
			Target->TakeDamage(Effect.DamagePerSecond, FDamageEvent(), InstigatorController, GetOwner());
		}
		if (Effect.RemainingSeconds <= 0.0f || !Target)
		{
			if (Target && Effect.Element == EWeaponElement::Water && Effect.OriginalWalkSpeed > 0.0f)
			{
				if (ACharacter* Character = Cast<ACharacter>(Target))
				{
					if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
					{
						Movement->MaxWalkSpeed = Effect.OriginalWalkSpeed;
					}
				}
			}
			ActiveEffects.RemoveAt(Index);
		}
	}
}
