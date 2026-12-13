#include "FateComponent.h"
#include "NeonWorldSubsystem.h"
#include "Kismet/GameplayStatics.h"

UFateComponent::UFateComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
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
	default:								return 0.0f;
	}
}

void UFateComponent::RegisterDeed(ELastNeonDeed Deed)
{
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
