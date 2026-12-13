#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "KarmaComponent.generated.h"

/**
 * Karma gracza — NEON jest karmą (decyzja Wiktora). Karma jest odrębna
 * od losu/moralności: los mówi, kim gracz jest w oczach świata i NEON-a
 * teraz; karma mówi, co do gracza WRÓCI w czasie. Rdzeń NEON-a
 * (karma.py) planuje powroty konsekwencji o 1-3 pokolenia świata
 * (Q-BRAIN: projekcje odroczone) i zapisuje decyzje karmiczne w księdze
 * odpowiedzialności; SCI może weryfikować twierdzenia o karmie gracza.
 *
 * Zła karma: łowcy nagród, wrogość NPC, zamknięte portale, gorsze
 * wydarzenia. Dobra karma: błogosławieństwa, bezpieczne podróże morskie,
 * lepsze wydarzenia, zaufanie NPC. NEON komentuje karmę gracza.
 */

/** Pasmo karmy (zgodne z rdzeniem: blessed >= 40, good >= 15, bad <= -15, cursed <= -40). */
UENUM(BlueprintType)
enum class EKarmaBand : uint8
{
	Blessed	UMETA(DisplayName = "Błogosławiony"),
	Good	UMETA(DisplayName = "Dobra karma"),
	Neutral	UMETA(DisplayName = "Neutralna"),
	Bad		UMETA(DisplayName = "Zła karma"),
	Cursed	UMETA(DisplayName = "Przeklęty")
};

/** Zaplanowany powrót karmy (rdzeń: pending_returns). */
USTRUCT(BlueprintType)
struct FKarmaPendingReturn
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString Effect;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString Cause;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	int32 DueGeneration = 0;
};

/** Aktywny efekt karmy działający na gracza w świecie. */
USTRUCT(BlueprintType)
struct FKarmaActiveEffect
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString Effect;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	int32 UntilGeneration = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnKarmaChanged, float, KarmaScore, EKarmaBand, Band);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnKarmaEffectActivated, FString, Effect);

/** Polska nazwa pasma karmy. */
inline FString GetKarmaBandDisplayName(EKarmaBand Band)
{
	switch (Band)
	{
	case EKarmaBand::Blessed:	return TEXT("Błogosławiony");
	case EKarmaBand::Good:		return TEXT("Dobra karma");
	case EKarmaBand::Bad:		return TEXT("Zła karma");
	case EKarmaBand::Cursed:	return TEXT("Przeklęty");
	default:					return TEXT("Neutralna karma");
	}
}

/**
 * Komponent karmy gracza: lustro stanu z rdzenia NEON-a (GET /karma,
 * pole karma w odpowiedziach /deed i /world-state) + lokalne skutki
 * w grze (portale, łowcy nagród, podróże morskie, wydarzenia).
 */
UCLASS(ClassGroup = (LastNeon), meta = (BlueprintSpawnableComponent))
class LASTNEON_API UKarmaComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UKarmaComponent();

	UFUNCTION(BlueprintPure, Category = "Karma")
	float GetKarmaScore() const { return KarmaScore; }

	UFUNCTION(BlueprintPure, Category = "Karma")
	EKarmaBand GetKarmaBand() const;

	UFUNCTION(BlueprintPure, Category = "Karma")
	FString GetKarmaBandName() const { return GetKarmaBandDisplayName(GetKarmaBand()); }

	UFUNCTION(BlueprintPure, Category = "Karma")
	TArray<FKarmaPendingReturn> GetPendingReturns() const { return PendingReturns; }

	UFUNCTION(BlueprintPure, Category = "Karma")
	TArray<FKarmaActiveEffect> GetActiveEffects() const { return ActiveEffects; }

	UFUNCTION(BlueprintPure, Category = "Karma")
	bool HasActiveEffect(const FString& Effect) const;

	/** Czy portale NEON-a są zamknięte dla gracza (zła karma). */
	UFUNCTION(BlueprintPure, Category = "Karma")
	bool ArePortalsClosed() const { return HasActiveEffect(TEXT("portal_closed")); }

	/** Presja łowców nagród 0..1 (powrót karmy po zabójstwach). */
	UFUNCTION(BlueprintPure, Category = "Karma")
	float GetBountyHunterPressure() const;

	/** Mnożnik bezpieczeństwa podróży morskich (błogosławieństwo > 1). */
	UFUNCTION(BlueprintPure, Category = "Karma")
	float GetTravelSafetyMultiplier() const;

	/** Mnożnik jakości wydarzeń świata dla gracza. */
	UFUNCTION(BlueprintPure, Category = "Karma")
	float GetEventQualityMultiplier() const;

	/** Komentarz NEON-a o karmie (UI/log; rdzeń zwraca neon_comment). */
	UFUNCTION(BlueprintPure, Category = "Karma")
	FString GetNeonComment() const { return NeonComment; }

	/**
	 * Zastosowanie stanu karmy z rdzenia (NeonWorldSubsystem parsuje JSON
	 * /karma, /deed i /world-state i woła tę metodę). Broadcastuje zmiany
	 * pasma i nowo aktywowane efekty.
	 */
	UFUNCTION(BlueprintCallable, Category = "Karma")
	void ApplyKarmaFromCore(float NewScore, const TArray<FKarmaPendingReturn>& NewPendingReturns,
		const TArray<FKarmaActiveEffect>& NewActiveEffects, const FString& NewNeonComment);

	UPROPERTY(BlueprintAssignable, Category = "Karma")
	FOnKarmaChanged OnKarmaChanged;

	UPROPERTY(BlueprintAssignable, Category = "Karma")
	FOnKarmaEffectActivated OnKarmaEffectActivated;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Karma")
	float KarmaScore = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Karma")
	TArray<FKarmaPendingReturn> PendingReturns;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Karma")
	TArray<FKarmaActiveEffect> ActiveEffects;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Karma")
	FString NeonComment;
};
