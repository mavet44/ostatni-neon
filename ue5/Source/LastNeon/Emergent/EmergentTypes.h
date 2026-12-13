#pragma once

#include "CoreMinimal.h"
#include "LastNeonTypes.h"
#include "EmergentTypes.generated.h"

/**
 * Typy warstwy emergentnej NEON-a (UE5).
 *
 * Emergencja: zachowania świata wyłaniają się z interakcji systemów
 * (pogoda × gatunki × karma × sejsmika × gospodarka × plotka), a nie
 * z osobnych skryptów. Te same reguły działają w rdzeniu NEON-a
 * (neon-core-server/emergent.py) i w kliencie Unity
 * (NEON/EmergentSystem.cs); podsystem UE5 jest trzecią implementacją
 * tego samego modelu — online synchronizuje się z rdzeniem
 * (GET /emergent), offline symuluje lokalnie.
 */

/** Sygnały wejściowe reguł emergencji (wszystkie 0..1). */
USTRUCT(BlueprintType)
struct FEmergentSignals
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Emergent")
	ELastNeonRegion Region = ELastNeonRegion::BielskoBiala;

	UPROPERTY(BlueprintReadWrite, Category = "Emergent")
	float Storm = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Emergent")
	float Rain = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Emergent")
	float Drought = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Emergent")
	float Night = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Emergent")
	float WolfFitness = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Emergent")
	float FireflyFitness = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Emergent")
	float GolemFitness = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Emergent")
	float RavenFitness = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Emergent")
	float Magic = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Emergent")
	float Vegetation = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Emergent")
	float Danger = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Emergent")
	float Seismic = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Emergent")
	float BadKarma = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Emergent")
	float GoodKarma = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Emergent")
	float Bounty = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Emergent")
	float Rumor = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Emergent")
	float PortalIsolation = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Emergent")
	float Scarcity = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Emergent")
	float Wealth = 0.0f;
};

/** Aktywny łańcuch emergentny: wyłonione zachowanie świata. */
USTRUCT(BlueprintType)
struct FEmergentChain
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Emergent")
	FString RuleId;

	UPROPERTY(BlueprintReadOnly, Category = "Emergent")
	FString NamePL;

	UPROPERTY(BlueprintReadOnly, Category = "Emergent")
	ELastNeonRegion Region = ELastNeonRegion::BielskoBiala;

	UPROPERTY(BlueprintReadOnly, Category = "Emergent")
	float Intensity = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Emergent")
	FString Narrative;

	/** Id decyzji w księdze odpowiedzialności rdzenia (puste offline). */
	UPROPERTY(BlueprintReadOnly, Category = "Emergent")
	FString DecisionId;

	/** Id twierdzenia SCI weryfikującego łańcuch (puste offline). */
	UPROPERTY(BlueprintReadOnly, Category = "Emergent")
	FString SCIClaimId;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEmergentChainEmerged, FEmergentChain, Chain);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEmergentChainExpired, FEmergentChain, Chain);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnEmergentUpdated);
