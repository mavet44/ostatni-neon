#include "BuildingPieceActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "DestructionComponent.h"
#include "InventoryComponent.h"
#include "BuildingComponent.h"
#include "SurvivalComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"

ABuildingPieceActor::ABuildingPieceActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f; // aura ogniska nie wymaga gęstego ticka

	// Multiplayer: budowle stawia i niszczy serwer; klienci widzą replikę.
	// Budowla jest statyczna — bez replikacji ruchu.
	SetReplicates(true);
	SetReplicateMovement(false);

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	RootComponent = MeshComponent;
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);

	DestructionComponent = CreateDefaultSubobject<UDestructionComponent>(TEXT("DestructionComponent"));

	FireLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FireLight"));
	FireLight->SetupAttachment(RootComponent);
	FireLight->SetRelativeLocation(FVector(0.0f, 0.0f, 60.0f));
	FireLight->SetIntensity(0.0f); // włączane tylko dla ogniska
	FireLight->SetLightColor(FColor(255, 170, 80));
	FireLight->SetAttenuationRadius(600.0f);
}

void ABuildingPieceActor::BeginPlay()
{
	Super::BeginPlay();
	if (DestructionComponent)
	{
		DestructionComponent->OnObjectDestroyed.AddDynamic(this, &ABuildingPieceActor::HandleDestroyed);
	}

	// Klient: wygląd zgodny z typem od razu po spawnie repliki (OnRep może przyjść później).
	if (!HasAuthority())
	{
		ApplyPieceVisuals();
	}
}

void ABuildingPieceActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ABuildingPieceActor, PieceType);
	DOREPLIFETIME(ABuildingPieceActor, ReplicatedStoredResources);
	DOREPLIFETIME(ABuildingPieceActor, ReinforcementLevel);
}

void ABuildingPieceActor::OnRep_PieceType()
{
	ApplyPieceVisuals();
}

void ABuildingPieceActor::OnRep_ReplicatedStoredResources()
{
	// Klient: odbuduj mapę zawartości skrzyni z lustrzanej tablicy serwera.
	StoredResources.Reset();
	for (const FLastNeonItemSlot& Slot : ReplicatedStoredResources)
	{
		if (Slot.bOccupied && Slot.Count > 0)
		{
			StoredResources.Add(Slot.Resource, Slot.Count);
		}
	}
}

void ABuildingPieceActor::RefreshStoredReplication()
{
	if (!HasAuthority())
	{
		return;
	}

	ReplicatedStoredResources.Reset();
	for (int32 i = 0; i <= static_cast<int32>(ELastNeonResource::Coins); ++i)
	{
		const ELastNeonResource Resource = static_cast<ELastNeonResource>(i);
		const int32 Count = GetStoredCount(Resource);
		if (Count > 0)
		{
			FLastNeonItemSlot Slot;
			Slot.Resource = Resource;
			Slot.Count = Count;
			Slot.bOccupied = true;
			ReplicatedStoredResources.Add(Slot);
		}
	}
}

void ABuildingPieceActor::ApplyPieceVisuals()
{
	if (IsCampfire())
	{
		if (FireLight)
		{
			FireLight->SetIntensity(1200.0f);
		}
		// Tag "Fire": AI wilków omija ogień (sprawdzany przy wyborze celu).
		Tags.AddUnique(FName(TEXT("Fire")));
	}
	else
	{
		if (FireLight)
		{
			FireLight->SetIntensity(0.0f);
		}
		Tags.Remove(FName(TEXT("Fire")));
	}
}

void ABuildingPieceActor::InitializePiece(EBuildingPiece InPieceType)
{
	// Typ i parametry budowli ustala serwer przy spawnie; klient dostaje je replikacją.
	if (!HasAuthority())
	{
		return;
	}

	PieceType = InPieceType;

	float Durability = 100.0f;
	int32 YieldAmount = 1;
	switch (PieceType)
	{
	case EBuildingPiece::Foundation:	Durability = 300.0f;	YieldAmount = 2;	break;
	case EBuildingPiece::Wall:			Durability = 200.0f;	YieldAmount = 1;	break;
	case EBuildingPiece::Roof:			Durability = 150.0f;	YieldAmount = 2;	break;
	case EBuildingPiece::Campfire:		Durability = 80.0f;		YieldAmount = 1;	break;
	case EBuildingPiece::Chest:			Durability = 120.0f;	YieldAmount = 2;	break;
	case EBuildingPiece::Workbench:		Durability = 150.0f;	YieldAmount = 3;	break;
	default:							break;
	}

	BaseMaxDurability = Durability;
	if (DestructionComponent)
	{
		DestructionComponent->MaxDurability = Durability;
		DestructionComponent->Durability = Durability;
		// Zniszczenie własnej budowli zwraca część drewna, bez XP i bez winy.
		DestructionComponent->YieldResource = ELastNeonResource::Wood;
		DestructionComponent->YieldAmount = YieldAmount;
		DestructionComponent->bCountsAsGuiltyDeed = false;
	}

	ApplyPieceVisuals();
}

void ABuildingPieceActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Aura ogniska zmienia statystyki — tylko serwer (klienci dostają wynik replikacją).
	if (HasAuthority() && IsCampfire())
	{
		ApplyCampfireAura(DeltaSeconds);
	}
}

void ABuildingPieceActor::ApplyCampfireAura(float DeltaSeconds)
{
	// Multiplayer: aura działa na wszystkich graczy w zasięgu, nie tylko gracza 0.
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APawn* PlayerPawn = It->Get() ? It->Get()->GetPawn() : nullptr;
		if (!PlayerPawn)
		{
			continue;
		}
		if (FVector::Dist(PlayerPawn->GetActorLocation(), GetActorLocation()) > CampfireAuraRadius)
		{
			continue;
		}
		if (USurvivalComponent* Survival = PlayerPawn->FindComponentByClass<USurvivalComponent>())
		{
			if (Survival->IsAlive())
			{
				Survival->Energy = FMath::Clamp(
					Survival->Energy + CampfireEnergyRegenPerSecond * DeltaSeconds,
					0.0f, Survival->MaxEnergy);
			}
		}
	}
}

bool ABuildingPieceActor::CookAndEat(AActor* Character)
{
	// Gotowanie zmienia ekwipunek i statystyki — rozstrzyga serwer (klient: Server RPC interakcji).
	if (!HasAuthority() || !IsCampfire() || !Character)
	{
		return false;
	}
	UInventoryComponent* Inventory = Character->FindComponentByClass<UInventoryComponent>();
	USurvivalComponent* Survival = Character->FindComponentByClass<USurvivalComponent>();
	if (!Inventory || !Survival || !Survival->IsAlive())
	{
		return false;
	}
	if (!Inventory->ConsumeResource(ELastNeonResource::Food, 1))
	{
		return false;
	}
	// Ugotowany posiłek syci lepiej niż surowa żywność.
	Survival->Heal(20.0f);
	Survival->Eat(40.0f);
	return true;
}

bool ABuildingPieceActor::Deposit(AActor* Character, ELastNeonResource Resource, int32 Amount)
{
	// Transfery zasobów waliduje serwer — klient nie może sam przenieść zasobów.
	if (!HasAuthority() || PieceType != EBuildingPiece::Chest || !Character || Amount <= 0)
	{
		return false;
	}
	UInventoryComponent* Inventory = Character->FindComponentByClass<UInventoryComponent>();
	if (!Inventory || !Inventory->ConsumeResource(Resource, Amount))
	{
		return false;
	}
	int32& Stored = StoredResources.FindOrAdd(Resource);
	Stored += Amount;
	RefreshStoredReplication();
	return true;
}

bool ABuildingPieceActor::Withdraw(AActor* Character, ELastNeonResource Resource, int32 Amount)
{
	if (!HasAuthority() || PieceType != EBuildingPiece::Chest || !Character || Amount <= 0)
	{
		return false;
	}
	int32* Stored = StoredResources.Find(Resource);
	if (!Stored || *Stored < Amount)
	{
		return false;
	}
	UInventoryComponent* Inventory = Character->FindComponentByClass<UInventoryComponent>();
	if (!Inventory)
	{
		return false;
	}
	*Stored -= Amount;
	Inventory->AddResource(Resource, Amount);
	RefreshStoredReplication();
	return true;
}

int32 ABuildingPieceActor::GetStoredCount(ELastNeonResource Resource) const
{
	const int32* Stored = StoredResources.Find(Resource);
	return Stored ? *Stored : 0;
}

void ABuildingPieceActor::HandleDestroyed(AActor* DestroyedObject, AActor* Instigator)
{
	// Zniszczenie rozstrzyga serwer; Destroy() na serwerze usuwa też repliki u klientów.
	if (!HasAuthority())
	{
		return;
	}

	// Skrzynia po zniszczeniu oddaje zawartość temu, kto ją rozbił.
	if (PieceType == EBuildingPiece::Chest && Instigator)
	{
		if (UInventoryComponent* Inventory = Instigator->FindComponentByClass<UInventoryComponent>())
		{
			for (const TPair<ELastNeonResource, int32>& Stored : StoredResources)
			{
				if (Stored.Value > 0)
				{
					Inventory->AddResource(Stored.Key, Stored.Value);
				}
			}
		}
		StoredResources.Reset();
	}
	Destroy();
}

float ABuildingPieceActor::GetSeismicDamageMultiplier() const
{
	float Multiplier = 1.0f;
	switch (FMath::Clamp(ReinforcementLevel, 0, 3))
	{
	case 1: Multiplier = 0.75f; break;
	case 2: Multiplier = 0.55f; break;
	case 3: Multiplier = 0.35f; break;
	default: Multiplier = 1.0f; break;
	}
	// Fundamenty są z natury odporniejsze na wstrząsy.
	if (PieceType == EBuildingPiece::Foundation)
	{
		Multiplier *= 0.8f;
	}
	return Multiplier;
}

float ABuildingPieceActor::GetStructuralIntegrityPercent() const
{
	return DestructionComponent ? DestructionComponent->GetDurabilityPercent() : 0.0f;
}

void ABuildingPieceActor::ApplySeismicStructuralDamage(float Magnitude, float RawDamage)
{
	// Wstrząsy symuluje serwer (SeismicSubsystem); klient widzi skutki replikacją wytrzymałości.
	if (!HasAuthority() || !DestructionComponent || RawDamage <= 0.0f || DestructionComponent->IsDestroyed())
	{
		return;
	}

	float Damage = RawDamage * GetSeismicDamageMultiplier();

	// Reguła trwałości domu: obrażenia stopniowe. Pojedynczy wstrząs
	// zadaje maks. 40% maks. wytrzymałości — dom nie zawala się od razu.
	// Wyjątek: najsilniejsze wstrząsy (magnituda >= 8) mogą zawalić
	// słabą budowlę (bez wzmocnień, integralność poniżej 30%).
	const bool bWeakBuilding = ReinforcementLevel <= 0 && GetStructuralIntegrityPercent() < 0.3f;
	const bool bCollapseAllowed = Magnitude >= 8.0f && bWeakBuilding;
	if (!bCollapseAllowed)
	{
		Damage = FMath::Min(Damage, DestructionComponent->MaxDurability * 0.4f);
		// Gradualność: wstrząs nie może sam z siebie zniszczyć budowli
		// o integralności >= 30% — zostawia co najmniej 5% wytrzymałości
		// do naprawy, chyba że budowla była już prawie zniszczona.
		if (GetStructuralIntegrityPercent() >= 0.3f)
		{
			Damage = FMath::Min(Damage, FMath::Max(0.0f, DestructionComponent->Durability - DestructionComponent->MaxDurability * 0.05f));
		}
	}

	// Obrażenia sejsmiczne nie dają zasobów ani winy (Instigator = nullptr).
	DestructionComponent->ApplyDestructionDamage(Damage, nullptr);
}

TMap<ELastNeonResource, int32> ABuildingPieceActor::GetRepairCost(AActor* Character) const
{
	TMap<ELastNeonResource, int32> Cost;
	if (!Character || !DestructionComponent)
	{
		return Cost;
	}
	const float MissingFraction = 1.0f - GetStructuralIntegrityPercent();
	if (MissingFraction <= 0.0f)
	{
		return Cost; // budowla sprawna — naprawa darmowa/niepotrzebna
	}
	if (UBuildingComponent* Building = Character->FindComponentByClass<UBuildingComponent>())
	{
		const FBuildingPieceCost BuildCost = Building->GetCost(PieceType);
		for (const TPair<ELastNeonResource, int32>& Entry : BuildCost.Costs)
		{
			// Naprawa tańsza niż budowa od zera: 30% kosztu budowy,
			// proporcjonalnie do udziału uszkodzeń (min. 1 sztuka).
			const int32 Amount = FMath::Max(1, FMath::CeilToInt(Entry.Value * 0.30f * MissingFraction));
			Cost.Add(Entry.Key, Amount);
		}
	}
	return Cost;
}

bool ABuildingPieceActor::RepairBuilding(AActor* Character)
{
	// Naprawa pobiera zasoby i zmienia wytrzymałość — tylko serwer.
	if (!HasAuthority() || !Character || !DestructionComponent || DestructionComponent->IsDestroyed())
	{
		return false;
	}
	if (GetStructuralIntegrityPercent() >= 1.0f)
	{
		return true; // nic do naprawy
	}
	UInventoryComponent* Inventory = Character->FindComponentByClass<UInventoryComponent>();
	if (!Inventory)
	{
		return false;
	}
	const TMap<ELastNeonResource, int32> Cost = GetRepairCost(Character);
	for (const TPair<ELastNeonResource, int32>& Entry : Cost)
	{
		if (Inventory->GetResourceCount(Entry.Key) < Entry.Value)
		{
			return false; // brak zasobów — naprawa nieudana, nic nie pobrano
		}
	}
	for (const TPair<ELastNeonResource, int32>& Entry : Cost)
	{
		Inventory->ConsumeResource(Entry.Key, Entry.Value);
	}
	DestructionComponent->RepairDurability(DestructionComponent->MaxDurability);
	return true;
}

TMap<ELastNeonResource, int32> ABuildingPieceActor::GetReinforcementCost() const
{
	TMap<ELastNeonResource, int32> Cost;
	switch (ReinforcementLevel)
	{
	case 0: // wzmocnione fundamenty
		Cost.Add(ELastNeonResource::Stone, 4);
		Cost.Add(ELastNeonResource::Scrap, 2);
		break;
	case 1: // stalowe wiązania
		Cost.Add(ELastNeonResource::Stone, 6);
		Cost.Add(ELastNeonResource::Scrap, 4);
		break;
	case 2: // runy stabilizujące
		Cost.Add(ELastNeonResource::RuneDust, 3);
		Cost.Add(ELastNeonResource::NeonShard, 2);
		Cost.Add(ELastNeonResource::Stone, 4);
		break;
	default:
		break; // poziom 3 = maksimum
	}
	return Cost;
}

bool ABuildingPieceActor::AddReinforcement(AActor* Character)
{
	// Wzmocnienie pobiera zasoby i zmienia parametry budowli — tylko serwer.
	if (!HasAuthority() || !Character || !DestructionComponent || ReinforcementLevel >= 3)
	{
		return false;
	}
	UInventoryComponent* Inventory = Character->FindComponentByClass<UInventoryComponent>();
	if (!Inventory)
	{
		return false;
	}
	const TMap<ELastNeonResource, int32> Cost = GetReinforcementCost();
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

	ReinforcementLevel++;
	// Każde wzmocnienie: +25% maks. wytrzymałości (kumulatywnie od bazy),
	// bieżąca wytrzymałość rośnie o ten sam przyrost.
	const float NewMax = BaseMaxDurability * FMath::Pow(1.25f, static_cast<float>(ReinforcementLevel));
	const float Growth = NewMax - DestructionComponent->MaxDurability;
	DestructionComponent->MaxDurability = NewMax;
	DestructionComponent->RepairDurability(Growth);
	return true;
}
