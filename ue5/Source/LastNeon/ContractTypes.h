#pragma once

#include "CoreMinimal.h"
#include "LastNeonTypes.h"
#include "ContractTypes.generated.h"

/**
 * Ścieżki kariery Last Neon (decyzja Wiktora):
 * - Łowca nagród: kontrakty na winnych z tablic ogłoszeń w miastach
 *   i portach, rangi i trudniejsze kontrakty, dobra karma za sprawiedliwe
 *   polowania; pojmanie żywcem = większa nagroda i lepsza karma;
 *   zabójstwo niewinnego przez pomyłkę = zła karma i utrata reputacji.
 * - Płatny zabójca: tajne kontrakty gildii zabójców (ukryte siedziby,
 *   rangi), ciche zabójstwa (skradanie, brak świadków = brak plotki,
 *   ale NEON jako karma zna prawdę), trucizny, zła karma i jej powrót
 *   w czasie, ryzyko łowców nagród; gildia chroni swoich (kryjówki,
 *   fałszywe tożsamości).
 *
 * Kontrakty generuje i weryfikuje rdzeń NEON-a (contracts.py):
 * GET /contracts?player=, POST /contracts/accept, POST /contracts/complete.
 */

/** Rodzaj kontraktu kariery. */
UENUM(BlueprintType)
enum class EContractKind : uint8
{
	BountyHunter	UMETA(DisplayName = "Kontrakt łowcy nagród"),
	GuildAssassin	UMETA(DisplayName = "Zlecenie gildii zabójców")
};

/** Status kontraktu. */
UENUM(BlueprintType)
enum class EContractStatus : uint8
{
	Available	UMETA(DisplayName = "Dostępny"),
	Accepted	UMETA(DisplayName = "Przyjęty"),
	Completed	UMETA(DisplayName = "Wykonany"),
	Failed		UMETA(DisplayName = "Nieudany"),
	Expired		UMETA(DisplayName = "Wygasł")
};

/** Kontrakt kariery (tablica łowców albo gildia zabójców). */
USTRUCT(BlueprintType)
struct FContract
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FName ContractId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	EContractKind Kind = EContractKind::BountyHunter;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString Title;

	/** Cel: NPC (npc_trader_krakow) albo gracz (player:Nazwa). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString TargetId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString TargetName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString TargetKind; // "player" albo "npc"

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	ELastNeonRegion Region = ELastNeonRegion::Krakow;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	float RewardCoins = 0.0f;

	/** Nagroda za pojmanie żywcem (łowca) — wyższa od nagrody za zabójstwo. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	float AliveRewardCoins = 0.0f;

	/** Premia za ciche zabójstwo bez świadków (gildia). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	float SilentRewardCoins = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	EContractStatus Status = EContractStatus::Available;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	int32 MinHunterReputation = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	int32 MinGuildReputation = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	int32 ExpiresGeneration = 0;
};

/** Stan karier gracza (rangi, reputacje, monety, ochrona gildii). */
USTRUCT(BlueprintType)
struct FCareerState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	int32 HunterReputation = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString HunterRank = TEXT("Nowicjusz tablicy");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	int32 HunterContractsCompleted = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	int32 GuildReputation = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString GuildRank = TEXT("Cień gildii");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	int32 GuildContractsCompleted = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	float CoinsEarned = 0.0f;

	/** Gildia chroni swoich: dostęp do kryjówek (reputacja >= 80). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	bool bHideoutAccess = false;

	/** Fałszywa tożsamość gildii: plotka o zabójstwach nie dociera do NPC. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	bool bFalseIdentity = false;
};

/** Polska nazwa rodzaju kontraktu. */
inline FString GetContractKindDisplayName(EContractKind Kind)
{
	return Kind == EContractKind::GuildAssassin
		? TEXT("Zlecenie gildii zabójców")
		: TEXT("Kontrakt łowcy nagród");
}

/** Polska nazwa statusu kontraktu. */
inline FString GetContractStatusDisplayName(EContractStatus Status)
{
	switch (Status)
	{
	case EContractStatus::Available:	return TEXT("Dostępny");
	case EContractStatus::Accepted:		return TEXT("Przyjęty");
	case EContractStatus::Completed:	return TEXT("Wykonany");
	case EContractStatus::Failed:		return TEXT("Nieudany");
	case EContractStatus::Expired:		return TEXT("Wygasł");
	default:							return TEXT("Kontrakt");
	}
}

/** Ranga łowcy nagród z reputacji (zgodna z rdzeniem contracts.py). */
inline FString GetHunterRankName(int32 Reputation)
{
	if (Reputation >= 300)
	{
		return TEXT("Legenda tablic");
	}
	if (Reputation >= 160)
	{
		return TEXT("Mistrz łowów");
	}
	if (Reputation >= 80)
	{
		return TEXT("Łowca");
	}
	if (Reputation >= 30)
	{
		return TEXT("Tropiciel");
	}
	return TEXT("Nowicjusz tablicy");
}

/** Ranga gildii zabójców z reputacji (zgodna z rdzeniem contracts.py). */
inline FString GetGuildRankName(int32 Reputation)
{
	if (Reputation >= 300)
	{
		return TEXT("Ręka NEON-a (szept)");
	}
	if (Reputation >= 160)
	{
		return TEXT("Mistrz cienia");
	}
	if (Reputation >= 80)
	{
		return TEXT("Truciciel");
	}
	if (Reputation >= 30)
	{
		return TEXT("Ostrze");
	}
	return TEXT("Cień gildii");
}
