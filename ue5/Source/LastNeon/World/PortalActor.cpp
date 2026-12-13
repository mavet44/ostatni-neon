#include "World/PortalActor.h"
#include "World/WorldMapSubsystem.h"
#include "NeonWorldSubsystem.h"
#include "SurvivalComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

APortalActor::APortalActor()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	InteractionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionSphere"));
	InteractionSphere->SetupAttachment(SceneRoot);
	InteractionSphere->SetSphereRadius(InteractionRadius);
	InteractionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);

	PortalLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("PortalLight"));
	PortalLight->SetupAttachment(SceneRoot);
	PortalLight->SetLightColor(FColor(80, 240, 255));
	PortalLight->SetIntensity(2500.0f);
	PortalLight->SetAttenuationRadius(1200.0f);

	Tags.Add(FName(TEXT("NeonPortal")));
}

void APortalActor::BeginPlay()
{
	Super::BeginPlay();
	RefreshOpenState();
}

void APortalActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	CooldownRemaining = FMath::Max(0.0f, CooldownRemaining - DeltaSeconds);
	PulseTime += DeltaSeconds;

	// Pulsowanie światła: otwarty portal świeci neonowo, zamknięty gaśnie.
	if (PortalLight)
	{
		const bool bOpen = IsPortalOpen() && CooldownRemaining <= 0.0f;
		const float Pulse = 0.75f + 0.25f * FMath::Sin(PulseTime * 2.5f);
		PortalLight->SetIntensity(bOpen ? 2500.0f * Pulse : 250.0f);
	}
}

bool APortalActor::GetRoute(FPortalRoute& OutRoute) const
{
	if (UWorld* World = GetWorld())
	{
		if (UWorldMapSubsystem* WorldMap = World->GetSubsystem<UWorldMapSubsystem>())
		{
			return WorldMap->FindPortalRoute(PortalName, OutRoute);
		}
	}
	return false;
}

void APortalActor::RefreshOpenState()
{
	ClosedReason.Reset();
	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GameInstance = World->GetGameInstance())
		{
			if (UNeonWorldSubsystem* Neon = GameInstance->GetSubsystem<UNeonWorldSubsystem>())
			{
				if (!Neon->IsPortalOpen(PortalName))
				{
					ClosedReason = Neon->GetPortalClosedReason(PortalName);
				}
			}
		}
	}
}

bool APortalActor::IsPortalOpen() const
{
	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GameInstance = World->GetGameInstance())
		{
			if (UNeonWorldSubsystem* Neon = GameInstance->GetSubsystem<UNeonWorldSubsystem>())
			{
				return Neon->IsPortalOpen(PortalName);
			}
		}
	}
	return true;
}

bool APortalActor::HasTravelerDiscoveredRoute_Implementation(AActor* Traveler) const
{
	// Domyślnie (beta): trasa odkryta, gdy gracz był w obu regionach.
	// Docelowo SaveGame gracza trzyma listę odkrytych portali.
	(void)Traveler;
	return true;
}

bool APortalActor::TravelThroughPortal(AActor* Traveler, FString& OutReason)
{
	OutReason.Reset();
	if (!Traveler)
	{
		OutReason = TEXT("Brak podróżnika.");
		return false;
	}

	FPortalRoute Route;
	if (!GetRoute(Route))
	{
		OutReason = TEXT("Portal nie ma trasy w mapie świata.");
		return false;
	}

	RefreshOpenState();
	if (!IsPortalOpen())
	{
		OutReason = ClosedReason.IsEmpty()
			? TEXT("NEON zamknął ten portal. Zostaje droga.")
			: ClosedReason;
		return false;
	}
	if (CooldownRemaining > 0.0f)
	{
		OutReason = FString::Printf(TEXT("Portal odpoczywa jeszcze %.0f s."), CooldownRemaining);
		return false;
	}
	if (bRequiresDiscovery && !HasTravelerDiscoveredRoute(Traveler))
	{
		OutReason = TEXT("Najpierw dotrzyj drogą do obu końców trasy — portal nie zastępuje podróży.");
		return false;
	}
	if (FVector::Dist2D(Traveler->GetActorLocation(), GetActorLocation()) > InteractionRadius * 1.5f)
	{
		OutReason = TEXT("Podejdź bliżej portalu.");
		return false;
	}

	// Koszt podróży: energia i mana (rzadka, magiczna alternatywa dla dróg).
	if (USurvivalComponent* Survival = Traveler->FindComponentByClass<USurvivalComponent>())
	{
		if (!Survival->SpendEnergy(Route.EnergyCost))
		{
			OutReason = TEXT("Za mało energii na podróż portalem.");
			return false;
		}
		if (!Survival->SpendMana(Route.ManaCost))
		{
			// Zwrot energii: podróż się nie odbyła.
			Survival->Energy = FMath::Min(Survival->MaxEnergy, Survival->Energy + Route.EnergyCost);
			OutReason = TEXT("Za mało many na podróż portalem.");
			return false;
		}
	}

	// Teleportacja na drugi koniec trasy (świat jest ciągły — bez
	// ekranu ładowania; World Partition strumieniuje nowy region).
	const FVector Destination = (bIsFromEnd ? Route.ToLocation : Route.FromLocation) + FVector(0.0f, 0.0f, 120.0f);
	Traveler->SetActorLocation(Destination, false, nullptr, ETeleportType::TeleportPhysics);

	if (UWorld* World = GetWorld())
	{
		if (UWorldMapSubsystem* WorldMap = World->GetSubsystem<UWorldMapSubsystem>())
		{
			WorldMap->SetCurrentPlayerRegion(WorldMap->GetRegionAtLocation(Destination));
		}
	}

	CooldownRemaining = Route.CooldownSeconds;
	return true;
}
