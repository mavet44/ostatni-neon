#include "MarketComponent.h"
#include "InventoryComponent.h"
#include "FateComponent.h"
#include "NeonWorldSubsystem.h"
#include "Emergent/EmergentSubsystem.h"
#include "NPC/NPCPsychologyComponent.h"
#include "NPC/ReputationSubsystem.h"
#include "Kismet/GameplayStatics.h"

UMarketComponent::UMarketComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 5.0f; // sprawdzanie zmiany dnia
	InitializeMarket();
}

void UMarketComponent::BeginPlay()
{
	Super::BeginPlay();
	LastRestockDate = FDateTime::Now().GetDate();
}

void UMarketComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Nowy dzień świata = nowe zapasy rynku.
	const FDateTime Today = FDateTime::Now().GetDate();
	if (Today != LastRestockDate)
	{
		LastRestockDate = Today;
		Restock();
	}
}

void UMarketComponent::InitializeMarket()
{
	BasePrices.Add(ELastNeonResource::Wood, 2);
	BasePrices.Add(ELastNeonResource::Stone, 2);
	BasePrices.Add(ELastNeonResource::Scrap, 5);
	BasePrices.Add(ELastNeonResource::NeonShard, 25);
	BasePrices.Add(ELastNeonResource::RuneDust, 20);
	BasePrices.Add(ELastNeonResource::Food, 6);
	BasePrices.Add(ELastNeonResource::Medicine, 18);
	BasePrices.Add(ELastNeonResource::Coins, 1);

	RestockAmounts.Add(ELastNeonResource::Wood, 50);
	RestockAmounts.Add(ELastNeonResource::Stone, 40);
	RestockAmounts.Add(ELastNeonResource::Scrap, 30);
	RestockAmounts.Add(ELastNeonResource::NeonShard, 10);
	RestockAmounts.Add(ELastNeonResource::RuneDust, 10);
	RestockAmounts.Add(ELastNeonResource::Food, 40);
	RestockAmounts.Add(ELastNeonResource::Medicine, 15);
	RestockAmounts.Add(ELastNeonResource::Coins, 10000);

	Restock();
}

void UMarketComponent::Restock()
{
	// Zapasy uzupełniane do poziomu startowego; nadwyżki ze sprzedaży graczy zostają.
	for (const TPair<ELastNeonResource, int32>& Entry : RestockAmounts)
	{
		int32& Current = Stock.FindOrAdd(Entry.Key);
		Current = FMath::Max(Current, Entry.Value);
	}
}

float UMarketComponent::GetRegionPriceMultiplier(ELastNeonResource Resource) const
{
	UGameInstance* GameInstance = UGameplayStatics::GetGameInstance(this);
	UNeonWorldSubsystem* Neon = GameInstance ? GameInstance->GetSubsystem<UNeonWorldSubsystem>() : nullptr;
	if (!Neon)
	{
		return 1.0f;
	}
	const FNeonRegionState Region = Neon->GetRegionState(MarketRegion);

	switch (Resource)
	{
	case ELastNeonResource::Food:
	case ELastNeonResource::Medicine:
		// Groźny region: żywność i lekarstwa drożeją.
		return 1.0f + FMath::Max(0, Region.Danger - 1) * 0.08f;
	case ELastNeonResource::NeonShard:
		// Wysoki poziom neonu: odłamki są pospolitsze i tańsze.
		return FMath::Clamp(1.2f - Region.NeonLevel * 0.05f, 0.6f, 1.2f);
	case ELastNeonResource::RuneDust:
		// Wysoki poziom magii: pył runiczny tańszy.
		return FMath::Clamp(1.2f - Region.MagicLevel * 0.05f, 0.6f, 1.2f);
	case ELastNeonResource::Wood:
		// Bujna roślinność: drewno tańsze.
		return FMath::Clamp(1.1f - Region.Vegetation * 0.03f, 0.7f, 1.1f);
	default:
		return 1.0f;
	}
}

float UMarketComponent::GetFatePriceMultiplier(AActor* Player) const
{
	if (!Player)
	{
		return 1.0f;
	}

	// Etap 7: rynek NPC ceny bierze z psychologii właściciela — handlarz
	// reaguje na to, jak ON widzi gracza (czysty rabat 0.8-0.9, winny przy
	// chciwym handlu 1.6), a nie na prawdziwą moralność gracza.
	if (AActor* MarketOwner = GetOwner())
	{
		if (UNPCPsychologyComponent* Psychology = MarketOwner->FindComponentByClass<UNPCPsychologyComponent>())
		{
			return Psychology->GetPriceMultiplierForPlayer(UReputationSubsystem::ResolvePlayerName(Player));
		}
	}

	// Rynek bez psychologii (np. automatyczny kram): fallback do prawdy o graczu.
	if (UFateComponent* Fate = Player->FindComponentByClass<UFateComponent>())
	{
		return Fate->GetMarketPriceMultiplier();
	}
	return 1.0f;
}

int32 UMarketComponent::GetBuyPrice(ELastNeonResource Resource, AActor* Player) const
{
	const int32* Base = BasePrices.Find(Resource);
	const float BasePrice = Base ? static_cast<float>(*Base) : 1.0f;
	if (Resource == ELastNeonResource::Coins)
	{
		return 1;
	}
	float Price = BasePrice * GetRegionPriceMultiplier(Resource) * GetFatePriceMultiplier(Player);
	// Emergencja: lancuchy gospodarcze regionu (susza/konflikty/rozkwit) zmieniaja ceny.
	if (UWorld* World = GetWorld())
	{
		if (UEmergentSubsystem* Emergent = World->GetSubsystem<UEmergentSubsystem>())
		{
			Price *= Emergent->GetPriceMultiplier(MarketRegion);
		}
	}
	return FMath::Max(1, FMath::RoundToInt(Price));
}

int32 UMarketComponent::GetSellPrice(ELastNeonResource Resource, AActor* Player) const
{
	if (Resource == ELastNeonResource::Coins)
	{
		return 1;
	}
	// Rynek skupuje po 60% ceny zakupu.
	return FMath::Max(1, FMath::RoundToInt(GetBuyPrice(Resource, Player) * 0.6f));
}

int32 UMarketComponent::GetStock(ELastNeonResource Resource) const
{
	const int32* Current = Stock.Find(Resource);
	return Current ? *Current : 0;
}

bool UMarketComponent::Buy(AActor* Player, ELastNeonResource Resource, int32 Amount)
{
	if (!Player || Amount <= 0 || Resource == ELastNeonResource::Coins)
	{
		return false;
	}

	// Etap 7: handlarz, który widzi gracza jako winnego (strach, odmowa,
	// konfrontacja, alarm, polowanie), zamyka handel — transakcja odrzucona.
	if (AActor* MarketOwner = GetOwner())
	{
		if (UNPCPsychologyComponent* Psychology = MarketOwner->FindComponentByClass<UNPCPsychologyComponent>())
		{
			if (!Psychology->CanTradeWithPlayer(UReputationSubsystem::ResolvePlayerName(Player)))
			{
				return false;
			}
		}
	}
	UInventoryComponent* Inventory = Player->FindComponentByClass<UInventoryComponent>();
	if (!Inventory)
	{
		return false;
	}
	if (GetStock(Resource) < Amount)
	{
		return false;
	}

	const int32 TotalPrice = GetBuyPrice(Resource, Player) * Amount;
	if (!Inventory->ConsumeResource(ELastNeonResource::Coins, TotalPrice))
	{
		return false;
	}

	Inventory->AddResource(Resource, Amount);
	int32& CurrentStock = Stock.FindOrAdd(Resource);
	CurrentStock -= Amount;

	OnTradeCompleted.Broadcast(Player, Resource, Amount, TotalPrice, true);
	return true;
}

bool UMarketComponent::Sell(AActor* Player, ELastNeonResource Resource, int32 Amount)
{
	if (!Player || Amount <= 0 || Resource == ELastNeonResource::Coins)
	{
		return false;
	}

	// Etap 7: odmowa handlu działa w obie strony (skup też zamknięty).
	if (AActor* MarketOwner = GetOwner())
	{
		if (UNPCPsychologyComponent* Psychology = MarketOwner->FindComponentByClass<UNPCPsychologyComponent>())
		{
			if (!Psychology->CanTradeWithPlayer(UReputationSubsystem::ResolvePlayerName(Player)))
			{
				return false;
			}
		}
	}
	UInventoryComponent* Inventory = Player->FindComponentByClass<UInventoryComponent>();
	if (!Inventory)
	{
		return false;
	}
	if (!Inventory->ConsumeResource(Resource, Amount))
	{
		return false;
	}

	const int32 TotalPrice = GetSellPrice(Resource, Player) * Amount;
	Inventory->AddResource(ELastNeonResource::Coins, TotalPrice);
	int32& CurrentStock = Stock.FindOrAdd(Resource);
	CurrentStock += Amount;

	OnTradeCompleted.Broadcast(Player, Resource, Amount, TotalPrice, false);
	return true;
}
