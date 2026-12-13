#include "UI/SCIWidget.h"
#include "Components/TextBlock.h"

void USCIWidget::NativeConstruct()
{
	Super::NativeConstruct();
	RebuildText();
}

void USCIWidget::SetSCIState(const TArray<FNeonSCIClaim>& Claims, const TArray<FNeonSCIError>& Errors, const FString& SelfCriticismSentence)
{
	CurrentClaims = Claims;
	CurrentErrors = Errors;
	CurrentSelfCriticismSentence = SelfCriticismSentence;
	RebuildText();
}

void USCIWidget::SetClaims(const TArray<FNeonSCIClaim>& Claims)
{
	CurrentClaims = Claims;
	RebuildText();
}

void USCIWidget::SetErrors(const TArray<FNeonSCIError>& Errors)
{
	CurrentErrors = Errors;
	RebuildText();
}

void USCIWidget::SetSelfCriticismSentence(const FString& Sentence)
{
	CurrentSelfCriticismSentence = Sentence;
	RebuildText();
}

FString USCIWidget::BuildClaimLine(const FNeonSCIClaim& Claim)
{
	FString Line = FString::Printf(
		TEXT("[%s %.2f] %s"),
		*GetSCIStatusDisplayName(Claim.Status),
		Claim.Confidence,
		*Claim.Text);

	if (!Claim.VerificationSummary.IsEmpty())
	{
		Line += FString::Printf(TEXT("\n  Weryfikacja: %s"), *Claim.VerificationSummary);
	}
	if (!Claim.EvidenceFor.IsEmpty())
	{
		Line += FString::Printf(TEXT("\n  Za: %s"), *Claim.EvidenceFor[0]);
	}
	if (!Claim.EvidenceAgainst.IsEmpty())
	{
		Line += FString::Printf(TEXT("\n  Przeciw: %s"), *Claim.EvidenceAgainst[0]);
	}
	if (!Claim.Critiques.IsEmpty())
	{
		Line += FString::Printf(TEXT("\n  Krytyka: %s"), *Claim.Critiques[0]);
	}
	if (!Claim.CorrectedClaimId.IsEmpty())
	{
		Line += FString::Printf(TEXT("\n  Poprawka: %s"), *Claim.CorrectedClaimId);
	}
	Line += Claim.bDecisionAllowed
		? TEXT("\n  Decyzja: dozwolona jako zweryfikowana.")
		: TEXT("\n  Decyzja: zablokowana albo tylko hipoteza.");
	return Line;
}

FString USCIWidget::BuildErrorLine(const FNeonSCIError& Error)
{
	FString Line = FString::Printf(TEXT("[%s] %s"), *Error.Severity, *Error.OriginalClaim);
	if (!Error.Correction.IsEmpty())
	{
		Line += FString::Printf(TEXT("\n  Poprawka: %s"), *Error.Correction);
	}
	if (!Error.Lesson.IsEmpty())
	{
		Line += FString::Printf(TEXT("\n  Lekcja: %s"), *Error.Lesson);
	}
	return Line;
}

void USCIWidget::RebuildText()
{
	int32 Verified = 0;
	int32 Corrected = 0;
	int32 Hypotheses = 0;
	for (const FNeonSCIClaim& Claim : CurrentClaims)
	{
		if (Claim.Status == ESCIClaimStatus::Verified) { ++Verified; }
		else if (Claim.Status == ESCIClaimStatus::Corrected || Claim.Status == ESCIClaimStatus::Rejected) { ++Corrected; }
		else { ++Hypotheses; }
	}

	if (TitleText)
	{
		TitleText->SetText(FText::FromString(TEXT("NEON — Self-Critical Intelligence")));
	}
	if (SummaryText)
	{
		SummaryText->SetText(FText::FromString(FString::Printf(
			TEXT("Twierdzenia: %d | zweryfikowane: %d | poprawione/odrzucone: %d | hipotezy/krytykowane: %d | błędy: %d"),
			CurrentClaims.Num(), Verified, Corrected, Hypotheses, CurrentErrors.Num())));
	}

	CachedClaimsText = TEXT("TWIERDZENIA NEON-A\n");
	if (CurrentClaims.IsEmpty())
	{
		CachedClaimsText += TEXT("Brak twierdzeń z rdzenia NEON-a. Połącz rdzeń albo poczekaj na cykl ewolucji.\n");
	}
	else
	{
		const int32 StartIndex = FMath::Max(0, CurrentClaims.Num() - 12);
		for (int32 Index = StartIndex; Index < CurrentClaims.Num(); ++Index)
		{
			CachedClaimsText += BuildClaimLine(CurrentClaims[Index]) + TEXT("\n");
		}
	}
	if (ClaimsText)
	{
		ClaimsText->SetText(FText::FromString(CachedClaimsText));
	}

	CachedErrorsText = TEXT("DZIENNIK BŁĘDÓW I LEKCJI\n");
	if (CurrentErrors.IsEmpty())
	{
		CachedErrorsText += TEXT("Brak zapisanych błędów. SCI zapisze lekcję, gdy dowody obalą twierdzenie.\n");
	}
	else
	{
		const int32 StartIndex = FMath::Max(0, CurrentErrors.Num() - 8);
		for (int32 Index = StartIndex; Index < CurrentErrors.Num(); ++Index)
		{
			CachedErrorsText += BuildErrorLine(CurrentErrors[Index]) + TEXT("\n");
		}
	}
	if (ErrorsText)
	{
		ErrorsText->SetText(FText::FromString(CachedErrorsText));
	}

	if (SelfCriticismText)
	{
		const FString Sentence = CurrentSelfCriticismSentence.IsEmpty()
			? TEXT("Samokrytyka: NEON oznaczy niepewność, zamiast ukrywać ją za pewnością.")
			: CurrentSelfCriticismSentence;
		SelfCriticismText->SetText(FText::FromString(Sentence));
	}
}
