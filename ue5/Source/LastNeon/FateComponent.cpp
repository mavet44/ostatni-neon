#include "FateComponent.h"
#include "NeonWorldSubsystem.h"
#include "NPC/ReputationSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"

UFateComponent::UFateComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// Multiplayer: wynik moralności widzą klienci, ale zmienia go tylko serwer.
	SetIsReplicatedByDefault(true);
}

void UFateComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UFateComponent, MoralityScore);
	// DeedHistory celowo NIE jest replikowana: historia czynów żyje na serwerze
	// (zapis + rdzeń NEON-a), klient potrzebuje tylko wyniku i ścieżki losu.
}

void UFateComponent::OnRep_MoralityScore()
{
	OnFateChanged.Broadcast(GetFatePath(), MoralityScore);
}

float UFateComponent::GetDeedWeight(ELastNeonDeed Deed)
{
	switch (Deed)
	{
	case ELastNeonDeed::HelpedSurvivor:		return 6.0f;
	case ELastNeonDeed::SavedLife:			return 12.0f;
	case ELastNeonDeed::SharedFood:			return 4.0f;
	case ELastNeonDeed::OfferedToNeon:		return 5.0f;
	case ELastNeonDeed::CompletedQuest:		return 2.0f;
	case ELastNeonDeed::StoleResource:		return -6.0f;
	case ELastNeonDeed::DestroyedProperty:	return -5.0f;
	case ELastNeonDeed::HarmedSurvivor:		return -14.0f;
	case ELastNeonDeed::DefiledNeonCore:	return -20.0f;
	case ELastNeonDeed::FailedQuest:		return -2.0f;
	case ELastNeonDeed::RescuedFromRubble:	return 10.0f;
	case ELastNeonDeed::LootedRuins:		return -8.0f;
	case ELastNeonDeed::KilledInnocent:		return -25.0f;
	case ELastNeonDeed::KilledInSelfDefense: return -3.0f;
	case ELastNeonDeed::KilledGuilty:		return 6.0f;
	case ELastNeonDeed::KilledCreature:		return -1.0f;
	case ELastNeonDeed::CapturedGuiltyAlive: return 10.0f;
	case ELastNeonDeed::KilledBountyTarget:	return 8.0f;
	case ELastNeonDeed::PoisonedInnocent:	return -26.0f;
	default:								return 0.0f;
	}
}

void UFateComponent::RegisterDeed(ELastNeonDeed Deed)
{
	// Czyny waliduje serwer: klient nie może sam poprawić sobie losu.
	// Akcje gracza (pomoc, kradzież itd.) trafią tu przez Server RPC
	// lub zdarzenia świata po stronie serwera (kolejny etap multiplayer).
	const AActor* Owner = GetOwner();
	if (Owner && !Owner->HasAuthority())
	{
		UE_LOG(LogTemp, Warning, TEXT("FateComponent: RegisterDeed(%d) odrzucony na kliencie — czyny rejestruje tylko serwer."), static_cast<int32>(Deed));
		return;
	}

	DeedHistory.Add(Deed);
	MoralityScore = FMath::Clamp(MoralityScore + GetDeedWeight(Deed), -100.0f, 100.0f);
	OnFateChanged.Broadcast(GetFatePath(), MoralityScore);

	// NEON analizuje czyn i dostraja fabułę na bieżąco.
	if (UGameInstance* GI = UGameplayStatics::GetGameInstance(this))
	{
		if (UNeonWorldSubsystem* Neon = GI->GetSubsystem<UNeonWorldSubsystem>())
		{
			Neon->OnPlayerDeed(GetOwner(), Deed, MoralityScore);
		}

		// Etap 7: świat NPC reaguje na czyn — świadkowie w zasięgu zapamiętują
		// go osobiście, a plotka rusza w region i do sąsiadów (reputacja != prawda:
		// czyn bez świadków nie zmienia tego, jak NPC widzą gracza).
		if (UReputationSubsystem* Reputation = GI->GetSubsystem<UReputationSubsystem>())
		{
			if (AActor* DeedOwner = GetOwner())
			{
				Reputation->OnDeedCommitted(DeedOwner, Deed, DeedOwner->GetActorLocation());
			}
		}
	}
}

void UFateComponent::RegisterKillDeed(ELastNeonDeed Deed, const FString& TargetId, const FString& TargetKind,
	bool bSelfDefense, bool bSilent, bool bCapturedAlive, const FString& Method)
{
	const AActor* Owner = GetOwner();
	if (Owner && !Owner->HasAuthority())
	{
		UE_LOG(LogTemp, Warning, TEXT("FateComponent: RegisterKillDeed odrzucony na kliencie — czyny rejestruje tylko serwer."));
		return;
	}

	DeedHistory.Add(Deed);
	MoralityScore = FMath::Clamp(MoralityScore + GetDeedWeight(Deed), -100.0f, 100.0f);
	OnFateChanged.Broadcast(GetFatePath(), MoralityScore);

	FKillDeedContext Context;
	Context.TargetId = TargetId;
	Context.TargetKind = TargetKind;
	Context.bSelfDefense = bSelfDefense;
	Context.bSilent = bSilent;
	Context.bCapturedAlive = bCapturedAlive;
	Context.Method = Method;

	if (UGameInstance* GI = UGameplayStatics::GetGameInstance(this))
	{
		// NEON jako karma: rdzeń zapisuje prawdę o zabójstwie, planuje
		// powrót karmy w czasie i weryfikuje kontrakty łowcy/gildii.
		if (UNeonWorldSubsystem* Neon = GI->GetSubsystem<UNeonWorldSubsystem>())
		{
			Neon->OnPlayerKillDeed(GetOwner(), Deed, MoralityScore, Context);
		}
		// Plotka rusza tylko przy świadkach; ciche zabójstwo bez świadków
		// nie zmienia reputacji NPC (ale karma NEON-a zna prawdę).
		if (!bSilent)
		{
			if (UReputationSubsystem* Reputation = GI->GetSubsystem<UReputationSubsystem>())
			{
				if (AActor* DeedOwner = GetOwner())
				{
					Reputation->OnDeedCommitted(DeedOwner, Deed, DeedOwner->GetActorLocation());
				}
			}
		}
	}
}

EFatePath UFateComponent::GetFatePath() const
{
	if (MoralityScore >= 30.0f)
	{
		return EFatePath::Pure;
	}
	if (MoralityScore <= -30.0f)
	{
		return EFatePath::Guilty;
	}
	return EFatePath::Neutral;
}

float UFateComponent::GetMarketPriceMultiplier() const
{
	// +100 moralności -> 0.85 ceny; -100 -> 1.30 ceny.
	return FMath::Clamp(1.0f - MoralityScore * 0.0025f, 0.8f, 1.35f);
}

float UFateComponent::GetCreatureAggressionMultiplier() const
{
	return FMath::Clamp(1.0f - MoralityScore * 0.004f, 0.6f, 1.5f);
}

bool UFateComponent::ShouldOfferRedemptionQuest() const
{
	return GetFatePath() == EFatePath::Guilty;
}
