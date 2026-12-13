#pragma once

#include "CoreMinimal.h"
#include "SCITypes.generated.h"

/**
 * Self-Critical Intelligence (SCI) — typy danych dla UE5.
 *
 * Definicja Wiktora: „Self-Critical Intelligence — mechanizm generowania
 * twierdzeń, krytykowania ich, weryfikacji dowodów i poprawiania błędów.
 * Dla Neona.”
 *
 * UE5 nie jest źródłem prawdy SCI: rejestr twierdzeń prowadzi rdzeń NEON-a.
 * Te struktury są widokiem admina Marcusa na twierdzenia, dowody, poprawki
 * i dziennik błędów NEON-a.
 */
UENUM(BlueprintType)
enum class ESCIClaimStatus : uint8
{
	Hypothesis	UMETA(DisplayName = "Hipoteza"),
	Criticized	UMETA(DisplayName = "Krytykowane"),
	Verified	UMETA(DisplayName = "Zweryfikowane"),
	Rejected	UMETA(DisplayName = "Odrzucone"),
	Corrected	UMETA(DisplayName = "Poprawione")
};

UENUM(BlueprintType)
enum class ESCIVerdict : uint8
{
	None				UMETA(DisplayName = "Brak werdyktu"),
	Supported			UMETA(DisplayName = "Wsparte"),
	PartiallySupported	UMETA(DisplayName = "Częściowo wsparte"),
	Refuted				UMETA(DisplayName = "Obalone"),
	Inconclusive		UMETA(DisplayName = "Nierozstrzygnięte")
};

USTRUCT(BlueprintType)
struct FNeonSCIClaim
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString Id;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString Text;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString Kind;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	ESCIClaimStatus Status = ESCIClaimStatus::Hypothesis;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString StatusPl = TEXT("hipoteza");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	ESCIVerdict Verdict = ESCIVerdict::None;

	/** Pewność po krytyce i weryfikacji dowodów (0..1), nie pewność absolutna. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	float Confidence = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	TArray<FString> EvidenceFor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	TArray<FString> EvidenceAgainst;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	TArray<FString> Critiques;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString VerificationSummary;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString CorrectedClaimId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString SelfCriticismSentence;

	/** Czy twierdzenie może sterować decyzją NEON-a jako zweryfikowane. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	bool bDecisionAllowed = false;

	/** Czy wolno użyć go wyłącznie jawnie jako hipotezy. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	bool bAllowedAsHypothesis = true;
};

USTRUCT(BlueprintType)
struct FNeonSCIError
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString Id;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString ClaimId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString OriginalClaim;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString Correction;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString CorrectedClaimId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString Lesson;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString Severity;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	int32 Generation = 0;
};

inline FString GetSCIStatusDisplayName(ESCIClaimStatus Status)
{
	switch (Status)
	{
	case ESCIClaimStatus::Hypothesis:	return TEXT("hipoteza");
	case ESCIClaimStatus::Criticized:	return TEXT("krytykowane");
	case ESCIClaimStatus::Verified:		return TEXT("zweryfikowane");
	case ESCIClaimStatus::Rejected:		return TEXT("odrzucone");
	case ESCIClaimStatus::Corrected:	return TEXT("poprawione");
	default:							return TEXT("hipoteza");
	}
}

inline ESCIClaimStatus SCIStatusFromName(const FString& Name)
{
	if (Name == TEXT("criticized") || Name == TEXT("krytykowane")) { return ESCIClaimStatus::Criticized; }
	if (Name == TEXT("verified") || Name == TEXT("zweryfikowane")) { return ESCIClaimStatus::Verified; }
	if (Name == TEXT("rejected") || Name == TEXT("odrzucone")) { return ESCIClaimStatus::Rejected; }
	if (Name == TEXT("corrected") || Name == TEXT("poprawione")) { return ESCIClaimStatus::Corrected; }
	return ESCIClaimStatus::Hypothesis;
}

inline ESCIVerdict SCIVerdictFromName(const FString& Name)
{
	if (Name == TEXT("supported")) { return ESCIVerdict::Supported; }
	if (Name == TEXT("partially_supported")) { return ESCIVerdict::PartiallySupported; }
	if (Name == TEXT("refuted")) { return ESCIVerdict::Refuted; }
	if (Name == TEXT("inconclusive")) { return ESCIVerdict::Inconclusive; }
	return ESCIVerdict::None;
}
