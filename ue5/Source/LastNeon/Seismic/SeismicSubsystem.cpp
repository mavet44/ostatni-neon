#include "Seismic/SeismicSubsystem.h"
#include "Seismic/EarthquakeCameraShake.h"
#include "Seismic/TerrainCrackActor.h"
#include "Seismic/SurvivorRubbleActor.h"
#include "NeonWorldSubsystem.h"
#include "QBRAIN/QBRAINSubsystem.h"
#include "QPY/SpatialProgramSubsystem.h"
#include "World/WorldMapSubsystem.h"
#include "DestructionComponent.h"
#include "BuildingPieceActor.h"
#include "QuestComponent.h"
#include "LastNeonCharacter.h"
#include "EchoCompanionActor.h"
#include "AIController.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Pawn.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

void USeismicSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Domyślne klasy systemu (można nadpisać w Blueprint/konfiguracji).
	if (!ShakeClass)
	{
		ShakeClass = UEarthquakeCameraShake::StaticClass();
	}
	if (!TerrainCrackClass)
	{
		TerrainCrackClass = ATerrainCrackActor::StaticClass();
	}
	if (!SurvivorRubbleClass)
	{
		SurvivorRubbleClass = ASurvivorRubbleActor::StaticClass();
	}

	RandomStream.GenerateNewSeed();

	UWorld* World = GetWorld();
	bAuthority = World && World->GetNetMode() != NM_Client;

	// NEON może zlecić wstrząs wydarzeniem dnia (bSeismic) — także pierwszego dnia.
	if (UNeonWorldSubsystem* Neon = GetNeon())
	{
		Neon->OnWorldEvent.AddDynamic(this, &USeismicSubsystem::OnNeonWorldEvent);
		bNeonBound = true;
	}

	// Sejsmika działa od pierwszego dnia świata: pierwsza kontrola po 60 s,
	// potem normalny rytm co 30 s. Tylko autorytet losuje wstrząsy.
	if (bAuthority && World)
	{
		World->GetTimerManager().SetTimer(ScheduleTimer, this, &USeismicSubsystem::ScheduleCheck,
			ScheduleCheckInterval, true, FirstCheckDelay);
	}
}

void USeismicSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		FTimerManager& Timers = World->GetTimerManager();
		Timers.ClearTimer(ScheduleTimer);
		for (TPair<int32, FTimerHandle>& Pair : EventTimers)
		{
			Timers.ClearTimer(Pair.Value);
		}
		for (FTimerHandle& Handle : AftershockTimers)
		{
			Timers.ClearTimer(Handle);
		}
	}
	if (UNeonWorldSubsystem* Neon = GetNeon())
	{
		Neon->OnWorldEvent.RemoveDynamic(this, &USeismicSubsystem::OnNeonWorldEvent);
	}
	Super::Deinitialize();
}

UNeonWorldSubsystem* USeismicSubsystem::GetNeon() const
{
	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GameInstance = World->GetGameInstance())
		{
			return GameInstance->GetSubsystem<UNeonWorldSubsystem>();
		}
	}
	return nullptr;
}

UWorldMapSubsystem* USeismicSubsystem::GetWorldMap() const
{
	if (UWorld* World = GetWorld())
	{
		return World->GetSubsystem<UWorldMapSubsystem>();
	}
	return nullptr;
}

UQBRAINSubsystem* USeismicSubsystem::GetQBRAIN() const
{
	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GameInstance = World->GetGameInstance())
		{
			return GameInstance->GetSubsystem<UQBRAINSubsystem>();
		}
	}
	return nullptr;
}

USpatialProgramSubsystem* USeismicSubsystem::GetQPY() const
{
	if (UWorld* World = GetWorld())
	{
		return World->GetSubsystem<USpatialProgramSubsystem>();
	}
	return nullptr;
}

// --- Harmonogram losowych wstrząsów ---

void USeismicSubsystem::ScheduleCheck()
{
	if (!bAuthority)
	{
		return;
	}
	UNeonWorldSubsystem* Neon = GetNeon();
	if (!Neon)
	{
		return; // bez stanu NEON-a nie wiemy, które regiony są sejsmiczne
	}
	if (!bNeonBound)
	{
		// NEON nie był gotowy przy Initialize — podepnij się teraz.
		Neon->OnWorldEvent.AddDynamic(this, &USeismicSubsystem::OnNeonWorldEvent);
		bNeonBound = true;
	}

	// Tylko regiony sejsmiczne (aktywność > 0). Regiony bezpieczne nigdy
	// nie dostają wstrząsów — domy gracza są tam w pełni bezpieczne.
	for (const ELastNeonRegion Region : Neon->GetSeismicRegions())
	{
		if (IsRegionActive(Region))
		{
			continue; // jeden wstrząs na region naraz
		}
		const int32 Activity = Neon->GetSeismicActivity(Region);
		float Chance = (Activity / 10.0f) * BaseChancePerCheck;
		if (UQBRAINSubsystem* QBRAIN = GetQBRAIN())
		{
			// Q-BRAIN 4D moduluje harmonogram prognozą ryzyka w czasie.
			// Mnożnik działa tylko wewnątrz istniejących stref sejsmicznych;
			// regiony bezpieczne nie są iterowane i pozostają bezpieczne.
			Chance *= QBRAIN->GetSeismicScheduleMultiplier(Region);
		}
		if (USpatialProgramSubsystem* QPY = GetQPY())
		{
			// QPY SPATIAL: pole sejsmiczne nad regionem moduluje harmonogram
			// geometrycznie. Pola ochronne zwracają 0 poza strefami sejsmicznymi.
			Chance *= QPY->GetSeismicScheduleMultiplier(Region);
		}
		if (RandomStream.FRand() < Chance)
		{
			const float Magnitude = RollScheduledMagnitude(Activity, Region);
			TriggerEarthquake(Region, Magnitude);
			break; // maks. jeden losowy wstrząs na kontrolę
		}
	}
}

float USeismicSubsystem::RollScheduledMagnitude(int32 Activity, ELastNeonRegion Region)
{
	// Potencjał magnitudy z aktywności regionu (ta sama formuła co wydarzenie NEON-a).
	float Magnitude = FMath::Clamp(2.0f + Activity * 0.6f + RandomStream.FRandRange(0.0f, 1.5f), 1.0f, 9.0f);

	// Silne wstrząsy (>= 6) są rzadkie: tylko przy aktywności >= 5,
	// tylko po cooldownie regionu i tylko z małą szansą na faktyczne >= 6.
	// W przeciwnym razie wstrząs schodzi do słabszego (4-6), który co
	// najwyżej lekko uszkadza budowle.
	if (Magnitude >= StrongMagnitudeThreshold)
	{
		if (USpatialProgramSubsystem* QPY = GetQPY())
		{
			// Bramka QPY: silny wstrząs tylko, gdy pole sejsmiczne regionu
			// i projekcja Q-BRAIN otwierają bramkę silnych wstrząsów.
			if (!QPY->IsStrongQuakeGateOpen(Region))
			{
				Magnitude = RandomStream.FRandRange(4.2f, StrongMagnitudeThreshold - 0.2f);
				return Magnitude;
			}
		}
		if (Activity < 5)
		{
			Magnitude = StrongMagnitudeThreshold - 0.4f;
		}
		else if (!IsStrongQuakeAllowed(Region))
		{
			Magnitude = RandomStream.FRandRange(4.2f, StrongMagnitudeThreshold - 0.2f);
		}
		else if (RandomStream.FRand() > StrongRollChance)
		{
			Magnitude = RandomStream.FRandRange(4.5f, StrongMagnitudeThreshold - 0.1f);
		}
	}
	return Magnitude;
}

bool USeismicSubsystem::IsStrongQuakeAllowed(ELastNeonRegion Region) const
{
	const FDateTime* Last = LastStrongQuakeByRegion.Find(Region);
	if (!Last)
	{
		return true;
	}
	// Dzień gry = dzień prawdziwego zegara (czwarty wymiar).
	return (FDateTime::Now() - *Last) >= FTimespan(StrongQuakeCooldownDays, 0, 0, 0);
}

bool USeismicSubsystem::IsRegionActive(ELastNeonRegion Region) const
{
	for (const FSeismicEvent& Event : ActiveEvents)
	{
		if (Event.Region == Region && Event.Phase != ESeismicPhase::Ended)
		{
			return true;
		}
	}
	return false;
}

// --- Wywoływanie wstrząsów ---

bool USeismicSubsystem::AdminTriggerEarthquake(ELastNeonRegion Region, float Magnitude)
{
	UNeonWorldSubsystem* Neon = GetNeon();
	if (!Neon || !Neon->IsSeismicRegion(Region))
	{
		// Admin też wywołuje trzęsienia tylko w strefach sejsmicznych.
		UE_LOG(LogTemp, Warning, TEXT("Seismic: admin odrzucony — region %s jest bezpieczny sejsmicznie."),
			*GetLastNeonRegionDisplayName(Region));
		if (Neon)
		{
			Neon->OnNeonMessage.Broadcast(TEXT("NEON — odmowa"),
				FString::Printf(TEXT("Region %s jest bezpieczny sejsmicznie. Trzęsienia ziemi występują tylko w strefach sejsmicznych."),
					*GetLastNeonRegionDisplayName(Region)));
		}
		return false;
	}
	// bAdminForced pomija losowość harmonogramu i cooldown silnych wstrząsów.
	return TriggerEarthquake(Region, Magnitude, FVector::ZeroVector, false, 0, true);
}

bool USeismicSubsystem::TriggerEarthquake(ELastNeonRegion Region, float Magnitude, FVector Epicenter, bool bAftershock, int32 ParentEventId, bool bAdminForced)
{
	if (!bAuthority)
	{
		return false; // wstrząsy wykonuje tylko autorytet (serwer / gra lokalna)
	}
	UNeonWorldSubsystem* Neon = GetNeon();
	if (!Neon || !Neon->IsSeismicRegion(Region))
	{
		// Reguła stref sejsmicznych jest twarda: region bezpieczny = brak wstrząsu.
		UE_LOG(LogTemp, Warning, TEXT("Seismic: odrzucono wstrząs w regionie bezpiecznym %s."),
			*GetLastNeonRegionDisplayName(Region));
		return false;
	}
	if (USpatialProgramSubsystem* QPY = GetQPY())
	{
		// QPY SPATIAL: pole ochronne NEON-a ma ostatnie słowo nad geometrią wstrząsu.
		if (!QPY->IsSeismicDestructionAllowed(Region))
		{
			UE_LOG(LogTemp, Warning, TEXT("Seismic: QPY odrzucił wstrząs w regionie %s (pole ochronne)."),
				*GetLastNeonRegionDisplayName(Region));
			return false;
		}
	}

	FSeismicEvent Event;
	Event.Id = NextEventId++;
	Event.Region = Region;
	Event.Magnitude = FMath::Clamp(Magnitude, 1.0f, 9.0f);
	Event.Epicenter = ResolveEpicenter(Region, Epicenter);
	Event.StartTime = FDateTime::Now();
	Event.Duration = 6.0f + Event.Magnitude * 1.5f;
	Event.bAftershock = bAftershock;
	Event.ParentId = ParentEventId;
	Event.bAdminForced = bAdminForced;
	Event.Phase = bAftershock ? ESeismicPhase::AftershockPhase : ESeismicPhase::Warning;

	ActiveEvents.Add(Event);
	BeginWarningPhase(Event);
	return true;
}

FVector USeismicSubsystem::ResolveEpicenter(ELastNeonRegion Region, const FVector& Requested)
{
	if (!Requested.IsNearlyZero())
	{
		return Requested;
	}
	// Epicentrum zawsze w regionie sejsmicznym wstrząsu.
	if (UWorldMapSubsystem* WorldMap = GetWorldMap())
	{
		return WorldMap->GetRandomPointInRegion(Region, RandomStream);
	}
	// Fallback bez mapy świata: okolice gracza (beta lokalna, jeden region gry).
	if (ACharacter* Player = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0))
	{
		const float Angle = RandomStream.FRandRange(0.0f, 2.0f * PI);
		const float Distance = RandomStream.FRandRange(500.0f, 2500.0f);
		return Player->GetActorLocation() + FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.0f);
	}
	return FVector::ZeroVector;
}

void USeismicSubsystem::BeginWarningPhase(const FSeismicEvent& Event)
{
	// NEON zapowiada wstrząs graczom i raportuje do rdzenia.
	// Guard: AnnounceEarthquake broadcastuje OnWorldEvent, a my sami
	// słuchamy tego delegata — bez blokady zapowiedź wywołałaby drugi wstrząs.
	if (UNeonWorldSubsystem* Neon = GetNeon())
	{
		bAnnouncingOwnEarthquake = true;
		Neon->AnnounceEarthquake(Event.Region, Event.Magnitude, Event.bAftershock);
		bAnnouncingOwnEarthquake = false;
	}

	OnEarthquakeWarning.Broadcast(Event);
	WarnEcho(Event);
	PanicCreaturesAndNPCs(Event, true); // zwierzęta wyczuwają drgania przed ludźmi

	// Wstrząs główny po fazie ostrzeżenia (wtórne ostrzegają krócej).
	const float Delay = Event.bAftershock ? WarningDuration * 0.5f : WarningDuration;
	FTimerHandle& Handle = EventTimers.FindOrAdd(Event.Id);
	FTimerDelegate Delegate = FTimerDelegate::CreateUObject(this, &USeismicSubsystem::StartMainShock, Event.Id);
	GetWorld()->GetTimerManager().SetTimer(Handle, Delegate, Delay, false);
}

FSeismicEvent* USeismicSubsystem::FindEvent(int32 EventId)
{
	for (FSeismicEvent& Event : ActiveEvents)
	{
		if (Event.Id == EventId)
		{
			return &Event;
		}
	}
	return nullptr;
}

void USeismicSubsystem::StartMainShock(int32 EventId)
{
	FSeismicEvent* EventPtr = FindEvent(EventId);
	if (!EventPtr)
	{
		return;
	}
	EventPtr->Phase = ESeismicPhase::MainShock;
	const FSeismicEvent Event = *EventPtr; // kopia: efekty mogą zmieniać listę zdarzeń

	// Silny wstrząs główny zamyka region na kolejne silne wstrząsy (3 dni gry).
	if (!Event.bAftershock && Event.Magnitude >= StrongMagnitudeThreshold)
	{
		LastStrongQuakeByRegion.Add(Event.Region, FDateTime::Now());
	}

	OnEarthquakeStarted.Broadcast(Event);

	PlayEarthquakeShake(Event);
	SpawnDustFX(Event);
	ApplyStructuralDamage(Event);
	ApplyRadialForce(Event);

	if (Event.Magnitude >= StrongMagnitudeThreshold)
	{
		SpawnTerrainCracks(Event);
	}
	if (Event.Magnitude >= 5.0f)
	{
		// Gruzowiska od magnitudy 5, żeby zadanie ratunkowe (>= 5) zawsze
		// miało kogo ratować; szczeliny dopiero od silnych wstrząsów (>= 6).
		SpawnSurvivorRubble(Event);
		AssignRescueQuests(Event);
	}
	PanicCreaturesAndNPCs(Event, false);

	FTimerHandle& Handle = EventTimers.FindOrAdd(Event.Id);
	FTimerDelegate Delegate = FTimerDelegate::CreateUObject(this, &USeismicSubsystem::EndEarthquake, Event.Id);
	GetWorld()->GetTimerManager().SetTimer(Handle, Delegate, Event.Duration, false);
}

void USeismicSubsystem::EndEarthquake(int32 EventId)
{
	FSeismicEvent* EventPtr = FindEvent(EventId);
	if (!EventPtr)
	{
		return;
	}
	EventPtr->Phase = ESeismicPhase::Ended;
	const FSeismicEvent Event = *EventPtr;

	OnEarthquakeEnded.Broadcast(Event);
	ActiveEvents.RemoveAll([EventId](const FSeismicEvent& E) { return E.Id == EventId; });
	EventTimers.Remove(EventId);

	if (!Event.bAftershock)
	{
		ScheduleAftershocks(Event);
	}
}

void USeismicSubsystem::ScheduleAftershocks(const FSeismicEvent& MainEvent)
{
	if (MainEvent.Magnitude < 4.5f)
	{
		return; // słabe wstrząsy nie mają wstrząsów wtórnych
	}
	// 30-60% szans, rosnąca z magnitudą wstrząsu głównego.
	const float Chance = FMath::Clamp(0.30f + (MainEvent.Magnitude - 4.0f) * 0.06f, 0.30f, 0.60f);
	if (RandomStream.FRand() >= Chance)
	{
		return;
	}
	const int32 Count = RandomStream.RandRange(1, 3);
	for (int32 i = 0; i < Count; ++i)
	{
		const float Delay = RandomStream.FRandRange(AftershockMinDelay, AftershockMaxDelay);
		const float Magnitude = FMath::Clamp(MainEvent.Magnitude - RandomStream.FRandRange(1.0f, 2.0f), 1.0f, 9.0f);
		// Epicentrum wtórne blisko głównego, nadal w tym samym regionie sejsmicznym.
		const float Angle = RandomStream.FRandRange(0.0f, 2.0f * PI);
		const float Offset = RandomStream.FRandRange(0.0f, GetDamageRadius(MainEvent.Magnitude) * 0.4f);
		const FVector Epicenter = MainEvent.Epicenter + FVector(FMath::Cos(Angle) * Offset, FMath::Sin(Angle) * Offset, 0.0f);

		FTimerHandle Handle;
		FTimerDelegate Delegate = FTimerDelegate::CreateUObject(this, &USeismicSubsystem::TriggerAftershock,
			MainEvent.Region, Magnitude, Epicenter, MainEvent.Id);
		GetWorld()->GetTimerManager().SetTimer(Handle, Delegate, Delay, false);
		AftershockTimers.Add(Handle);
	}
}

void USeismicSubsystem::TriggerAftershock(ELastNeonRegion Region, float Magnitude, FVector Epicenter, int32 ParentEventId)
{
	TriggerEarthquake(Region, Magnitude, Epicenter, true, ParentEventId, false);
}

// --- Efekty wstrząsu głównego ---

float USeismicSubsystem::GetDamageRadius(float Magnitude) const
{
	return 600.0f + Magnitude * 420.0f;
}

float USeismicSubsystem::GetFeelRadius(float Magnitude) const
{
	// Odczuwanie sięga znacznie dalej niż zniszczenia (sąsiednie regiony).
	return 2500.0f + Magnitude * 1300.0f;
}

float USeismicSubsystem::GetFeltIntensityAt(FVector Location) const
{
	float Best = 0.0f;
	for (const FSeismicEvent& Event : ActiveEvents)
	{
		if (Event.Phase == ESeismicPhase::Ended)
		{
			continue;
		}
		const float Distance = FVector::Dist2D(Location, Event.Epicenter);
		const float Attenuation = FMath::Clamp(1.0f - Distance / GetFeelRadius(Event.Magnitude), 0.0f, 1.0f);
		float Intensity = Event.Magnitude * Attenuation;
		if (Event.Phase == ESeismicPhase::Warning || Event.Phase == ESeismicPhase::AftershockPhase)
		{
			Intensity *= 0.25f; // drgania zapowiadające wstrząs główny
		}
		Best = FMath::Max(Best, Intensity);
	}
	return Best;
}

void USeismicSubsystem::PlayEarthquakeShake(const FSeismicEvent& Event)
{
	if (!ShakeClass)
	{
		return;
	}
	// Promienie rosną z magnitudą, natężenie maleje z odległością:
	// przy epicentrum pełne drżenie, w sąsiednich regionach słabe.
	UGameplayStatics::PlayWorldCameraShake(GetWorld(), ShakeClass, Event.Epicenter,
		GetDamageRadius(Event.Magnitude) * 0.6f, GetFeelRadius(Event.Magnitude), 1.0f, true);
}

void USeismicSubsystem::SpawnDustFX(const FSeismicEvent& Event)
{
	if (!DustFX)
	{
		return; // brak assetu FX — wstrząs działa czysto logicznie
	}
	UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), DustFX, FindGroundLocation(Event.Epicenter));
}

bool USeismicSubsystem::IsActorInDamageZone(const AActor* Actor, const FSeismicEvent& Event) const
{
	if (!Actor)
	{
		return false;
	}
	const FVector Location = Actor->GetActorLocation();
	// Twarda reguła: zniszczenia tylko w regionie epicentrum.
	// Bez mapy świata fallbackiem jest sam promień zniszczeń.
	if (UWorldMapSubsystem* WorldMap = GetWorldMap())
	{
		if (WorldMap->GetRegionAtLocation(Location) != Event.Region)
		{
			return false;
		}
	}
	return FVector::Dist2D(Location, Event.Epicenter) <= GetDamageRadius(Event.Magnitude);
}

void USeismicSubsystem::ApplyStructuralDamage(const FSeismicEvent& Event)
{
	// Poniżej magnitudy 4 nie ma obrażeń strukturalnych — tylko drżenie i panika.
	if (Event.Magnitude < 4.0f)
	{
		return;
	}
	const float DamageRadius = GetDamageRadius(Event.Magnitude);

	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* Actor = *It;
		UDestructionComponent* Destruction = Actor->FindComponentByClass<UDestructionComponent>();
		if (!Destruction || Destruction->IsDestroyed())
		{
			continue;
		}
		if (Cast<ASurvivorRubbleActor>(Actor))
		{
			continue; // gruzowisko już się zawaliło — wstrząs go nie dobija
		}
		if (!IsActorInDamageZone(Actor, Event))
		{
			continue; // poza regionem sejsmicznym albo poza promieniem zniszczeń
		}

		const float Distance = FVector::Dist2D(Actor->GetActorLocation(), Event.Epicenter);
		const float Attenuation = FMath::Pow(FMath::Clamp(1.0f - Distance / DamageRadius, 0.0f, 1.0f), 1.5f);
		// Nieliniowo: słabe wstrząsy prawie nie szkodzą, silne niszczą ruiny.
		const float RawDamage = FMath::Pow(Event.Magnitude - 3.0f, 2.0f) * StructuralDamageCoefficient * Attenuation;
		if (RawDamage <= 0.5f)
		{
			continue;
		}

		if (ABuildingPieceActor* Piece = Cast<ABuildingPieceActor>(Actor))
		{
			// Dom gracza: wzmocnienia + cap 40% na wstrząs (reguła trwałości domu).
			Piece->ApplySeismicStructuralDamage(Event.Magnitude, RawDamage);
		}
		else
		{
			// Ruiny i obiekty świata zawalają się normalnie.
			Destruction->ApplyDestructionDamage(RawDamage, nullptr);
		}
	}
}

void USeismicSubsystem::ApplyRadialForce(const FSeismicEvent& Event)
{
	const float Radius = GetDamageRadius(Event.Magnitude) * 1.2f;
	const float Strength = Event.Magnitude * RadialForcePerMagnitude;

	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* Actor = *It;
		if (FVector::Dist2D(Actor->GetActorLocation(), Event.Epicenter) > Radius)
		{
			continue;
		}
		TArray<UPrimitiveComponent*> Components;
		Actor->GetComponents<UPrimitiveComponent>(Components);
		for (UPrimitiveComponent* Component : Components)
		{
			if (Component && Component->IsSimulatingPhysics())
			{
				Component->AddRadialForce(Event.Epicenter, Radius, Strength, RIF_Linear, true);
			}
		}
	}
}

FVector USeismicSubsystem::FindGroundLocation(const FVector& Point) const
{
	const FVector Start = Point + FVector(0.0f, 0.0f, 2000.0f);
	const FVector End = Point - FVector(0.0f, 0.0f, 2000.0f);
	FHitResult Hit;
	FCollisionQueryParams Params;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_WorldStatic, Params))
	{
		return Hit.ImpactPoint + FVector(0.0f, 0.0f, 5.0f);
	}
	return Point;
}

void USeismicSubsystem::SpawnTerrainCracks(const FSeismicEvent& Event)
{
	if (!TerrainCrackClass)
	{
		return;
	}
	const int32 Count = FMath::Clamp(FMath::RoundToInt(Event.Magnitude) - 4, 1, 5);
	const float DamageRadius = GetDamageRadius(Event.Magnitude);
	UWorldMapSubsystem* WorldMap = GetWorldMap();

	for (int32 i = 0; i < Count; ++i)
	{
		const float Angle = RandomStream.FRandRange(0.0f, 2.0f * PI);
		const float Distance = RandomStream.FRandRange(100.0f, DamageRadius * 0.7f);
		const FVector Point = Event.Epicenter + FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.0f);
		const FVector Ground = FindGroundLocation(Point);
		// Szczeliny tylko w regionie sejsmicznym wstrząsu.
		if (WorldMap && WorldMap->GetRegionAtLocation(Ground) != Event.Region)
		{
			continue;
		}
		const FRotator Rotation(0.0f, RandomStream.FRandRange(0.0f, 360.0f), 0.0f);
		if (ATerrainCrackActor* Crack = GetWorld()->SpawnActor<ATerrainCrackActor>(TerrainCrackClass, Ground, Rotation))
		{
			Crack->InitializeCrack(Event.Magnitude, RandomStream.FRand() < 0.5f);
		}
	}
}

void USeismicSubsystem::SpawnSurvivorRubble(const FSeismicEvent& Event)
{
	if (!SurvivorRubbleClass)
	{
		return;
	}
	const int32 Count = Event.Magnitude >= StrongMagnitudeThreshold
		? RandomStream.RandRange(1, 3)
		: RandomStream.RandRange(1, 2);
	UWorldMapSubsystem* WorldMap = GetWorldMap();

	for (int32 i = 0; i < Count; ++i)
	{
		FVector Point;
		if (WorldMap)
		{
			Point = WorldMap->GetRandomPointInRegion(Event.Region, RandomStream);
		}
		else
		{
			const float Angle = RandomStream.FRandRange(0.0f, 2.0f * PI);
			const float Distance = RandomStream.FRandRange(200.0f, GetDamageRadius(Event.Magnitude) * 0.8f);
			Point = Event.Epicenter + FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.0f);
		}
		const FVector Ground = FindGroundLocation(Point);
		// Gruzowiska tylko w regionie sejsmicznym wstrząsu.
		if (WorldMap && WorldMap->GetRegionAtLocation(Ground) != Event.Region)
		{
			continue;
		}
		const FRotator Rotation(0.0f, RandomStream.FRandRange(0.0f, 360.0f), 0.0f);
		if (ASurvivorRubbleActor* Rubble = GetWorld()->SpawnActor<ASurvivorRubbleActor>(SurvivorRubbleClass, Ground, Rotation))
		{
			Rubble->InitializeRubble(Event.Magnitude);
		}
	}
}

void USeismicSubsystem::PanicCreaturesAndNPCs(const FSeismicEvent& Event, bool bWarningPhase)
{
	// W fazie ostrzeżenia uciekają tylko ci w strefie zniszczeń (wyczuwają drgania),
	// przy wstrząsie głównym wszyscy w promieniu odczuwania.
	const float Radius = bWarningPhase ? GetDamageRadius(Event.Magnitude) : GetFeelRadius(Event.Magnitude);

	for (TActorIterator<APawn> It(GetWorld()); It; ++It)
	{
		APawn* Pawn = *It;
		if (!Pawn || Pawn->IsPlayerControlled())
		{
			continue;
		}
		// Stworzenia mają AIController; NPC poznajemy po tagu "NPC".
		// Bez AIController nie ma jak wydać ruchu — taki pawn zostaje.
		AAIController* AI = Cast<AAIController>(Pawn->GetController());
		if (!AI)
		{
			continue;
		}
		const FVector Location = Pawn->GetActorLocation();
		if (FVector::Dist2D(Location, Event.Epicenter) > Radius)
		{
			continue;
		}
		// Ucieczka na otwartą przestrzeń: prosto od epicentrum, wysokość bez zmian.
		FVector FleeDirection = Location - Event.Epicenter;
		FleeDirection.Z = 0.0f;
		if (FleeDirection.IsNearlyZero())
		{
			const float Angle = RandomStream.FRandRange(0.0f, 2.0f * PI);
			FleeDirection = FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f);
		}
		FleeDirection.Normalize();
		FVector FleeTarget = Location + FleeDirection * 1500.0f;
		FleeTarget.Z = Location.Z;
		AI->MoveToLocation(FleeTarget, 80.0f);
	}
}

void USeismicSubsystem::WarnEcho(const FSeismicEvent& Event)
{
	for (TActorIterator<AEchoCompanionActor> It(GetWorld()); It; ++It)
	{
		if (AEchoCompanionActor* Echo = *It)
		{
			Echo->WarnAboutEarthquake(Event.Region, Event.Magnitude);
		}
	}
}

void USeismicSubsystem::AssignRescueQuests(const FSeismicEvent& Event)
{
	UWorldMapSubsystem* WorldMap = GetWorldMap();
	for (TActorIterator<ALastNeonCharacter> It(GetWorld()); It; ++It)
	{
		ALastNeonCharacter* Player = *It;
		if (!Player || !Player->QuestComponent)
		{
			continue;
		}
		// Zadanie dostają gracze przebywający w regionie sejsmicznym wstrząsu.
		const bool bInRegion = WorldMap
			? WorldMap->GetRegionAtLocation(Player->GetActorLocation()) == Event.Region
			: FVector::Dist2D(Player->GetActorLocation(), Event.Epicenter) <= GetDamageRadius(Event.Magnitude);
		if (bInRegion)
		{
			Player->QuestComponent->AcceptQuest(FName(TEXT("Seismic_RescueSurvivors")));
		}
	}
}

// --- Reakcja na wydarzenia NEON-a ---

void USeismicSubsystem::OnNeonWorldEvent(FNeonWorldEvent Event)
{
	if (!bAuthority || bAnnouncingOwnEarthquake || !Event.bSeismic)
	{
		return;
	}
	// Wydarzenie dnia NEON-a „Wstrząs sejsmiczny": zaplanuj wstrząs
	// w tym regionie o tej magnitudzie. Silne wstrząsy nadal podlegają
	// cooldownowi regionu — NEON dostaje wtedy słabszy wstrząs.
	float Magnitude = Event.Magnitude;
	if (Magnitude >= StrongMagnitudeThreshold && !IsStrongQuakeAllowed(Event.Region))
	{
		UE_LOG(LogTemp, Log, TEXT("Seismic: wstrząs NEON-a w regionie %s osłabiony do %.1f (cooldown silnych wstrząsów)."),
			*GetLastNeonRegionDisplayName(Event.Region), StrongMagnitudeThreshold - 0.5f);
		Magnitude = StrongMagnitudeThreshold - 0.5f;
	}
	TriggerEarthquake(Event.Region, Magnitude);
}
