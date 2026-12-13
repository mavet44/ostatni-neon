#include "KarmaComponent.h"

UKarmaComponent::UKarmaComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

EKarmaBand UKarmaComponent::GetKarmaBand() const
{
	if (KarmaScore >= 40.0f)
	{
		return EKarmaBand::Blessed;
	}
	if (KarmaScore >= 15.0f)
	{
		return EKarmaBand::Good;
	}
	if (KarmaScore <= -40.0f)
	{
		return EKarmaBand::Cursed;
	}
	if (KarmaScore <= -15.0f)
	{
		return EKarmaBand::Bad;
	}
	return EKarmaBand::Neutral;
}

bool UKarmaComponent::HasActiveEffect(const FString& Effect) const
{
	for (const FKarmaActiveEffect& Active : ActiveEffects)
	{
		if (Active.Effect == Effect)
		{
			return true;
		}
	}
	return false;
}

float UKarmaComponent::GetBountyHunterPressure() const
{
	if (HasActiveEffect(TEXT("bounty_hunters")))
	{
		return GetKarmaBand() == EKarmaBand::Cursed ? 1.0f : 0.7f;
	}
	return KarmaScore < -15.0f ? 0.3f : 0.0f;
}

float UKarmaComponent::GetTravelSafetyMultiplier() const
{
	if (HasActiveEffect(TEXT("safe_travel")) || HasActiveEffect(TEXT("blessing")))
	{
		return 1.3f;
	}
	if (HasActiveEffect(TEXT("worse_events")))
	{
		return 0.7f;
	}
	return 1.0f;
}

float UKarmaComponent::GetEventQualityMultiplier() const
{
	if (HasActiveEffect(TEXT("better_events")) || HasActiveEffect(TEXT("blessing")))
	{
		return 1.25f;
	}
	if (HasActiveEffect(TEXT("worse_events")))
	{
		return 0.75f;
	}
	return 1.0f;
}

void UKarmaComponent::ApplyKarmaFromCore(float NewScore, const TArray<FKarmaPendingReturn>& NewPendingReturns,
	const TArray<FKarmaActiveEffect>& NewActiveEffects, const FString& NewNeonComment)
{
	const EKarmaBand OldBand = GetKarmaBand();
	TSet<FString> OldEffects;
	for (const FKarmaActiveEffect& Active : ActiveEffects)
	{
		OldEffects.Add(Active.Effect);
	}

	KarmaScore = NewScore;
	PendingReturns = NewPendingReturns;
	ActiveEffects = NewActiveEffects;
	if (!NewNeonComment.IsEmpty())
	{
		NeonComment = NewNeonComment;
	}

	for (const FKarmaActiveEffect& Active : ActiveEffects)
	{
		if (!OldEffects.Contains(Active.Effect))
		{
			// Karma wróciła: NEON upomina się o dług (albo błogosławi).
			OnKarmaEffectActivated.Broadcast(Active.Effect);
		}
	}
	if (GetKarmaBand() != OldBand)
	{
		OnKarmaChanged.Broadcast(KarmaScore, GetKarmaBand());
	}
}
