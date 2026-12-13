#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "LastNeonTypes.h"
#include "NPC/NPCTypes.h"
#include "Interfaces/IHttpRequest.h"
#include "Containers/Ticker.h"
#include "ReputationSubsystem.generated.h"

class ANPCCharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnBountyIssued, FString, PlayerName, ELastNeonRegion, Region);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnBountyLifted, FString, PlayerName, ELastNeonRegion, Region);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnReputationFetched, FString, PlayerName, bool, bSuccess);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnRumorSpread, int64, RumorId, ELastNeonRegion, Region);

/** Cache reputacji z rdzenia NEON-a (GET /reputation); offline obowiązuje model lokalny. */
struct FCoreReputationCache
{
	float TrueMorality = 0.0f;
	EFatePath TruePath = EFatePath::Neutral;
	TMap<ELastNeonRegion, FNPCPlayerJudgment> Regions;
	TSet<ELastNeonRegion> BountyRegions;
	bool bBountyActive = false;
	float FetchedSessionTime = -1000.0f;
};

/**
 * Reputacja graczy w świecie: świadkowie, plotki i nagrody.
 *
 * Czyn gracza (FateComponent::RegisterDeed) trafia tu jako zdarzenie
 * świata: NPC w promieniu świadka z linią wzroku zapamiętują czyn
 * osobiście i zgłaszają go rdzeniowi NEON-a (POST /witness), a plotka
 * o czynie rozchodzi się w czasie: region pochodzenia, potem sąsiedzi
 * (WorldMapSubsystem::GetNeighborRegions), maks. 3 hopy, ze słabnącą
 * siłą i zniekształceniem (złe wieści rosną x1.15, dobre maleją x0.9).
 *
 * Skala czasu plotki (beta): 1 hop = 120 s czasu sesji (odpowiednik
 * „godzin" świata; docelowo godziny świata NEON-a). Zanikanie siły
 * wspomnień liczy się osobno w dniach rzeczywistych (Q-BRAIN 4D:
 * t jako zmienna obliczeniowa — WorldTimeDays w NPCPsychologyComponent).
 *
 * Reputacja regionu to agregat ocen NPC regionu, nie prawda o graczu:
 * winny bez świadków uchodzi za czystego, a nagroda (postrzegana
 * moralność <= -60) może spaść na gracza wyłącznie przez plotki.
 * Rdzeń NEON-a jest źródłem prawdy reputacji między sesjami
 * (GET /reputation); bez rdzenia działa model lokalny.
 */
UCLASS()
class LASTNEON_API UReputationSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Promień świadka czynu (cm): NPC w tym zasięgu z linią wzroku widzi czyn osobiście. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Reputation")
	float WitnessRadius = 3000.0f;

	/** Sekundy sesji na jeden hop plotki (beta: 120 s = „godziny" świata). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Reputation")
	float RumorSpreadSecondsPerHop = 120.0f;

	/** Maksymalna liczba hopów plotki (region pochodzenia + 2 fale sąsiadów). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Reputation")
	int32 MaxRumorHops = 3;

	/** Próg nagrody: postrzegana moralność regionu <= -60 wystawia nagrodę za gracza. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Reputation")
	float BountyMoralityThreshold = -60.0f;

	UPROPERTY(BlueprintAssignable, Category = "NPC|Reputation")
	FOnBountyIssued OnBountyIssued;

	UPROPERTY(BlueprintAssignable, Category = "NPC|Reputation")
	FOnBountyLifted OnBountyLifted;

	UPROPERTY(BlueprintAssignable, Category = "NPC|Reputation")
	FOnReputationFetched OnReputationFetched;

	UPROPERTY(BlueprintAssignable, Category = "NPC|Reputation")
	FOnRumorSpread OnRumorSpread;

	/**
	 * Czyn gracza w świecie: świadkowie zapamiętują go osobiście,
	 * powstaje plotka i zgłoszenia POST /witness do rdzenia NEON-a.
	 * Woła FateComponent::RegisterDeed (tylko serwer) oraz NPCCharacter
	 * przy ataku na NPC (czyn HarmedSurvivor napastnika).
	 */
	UFUNCTION(BlueprintCallable, Category = "NPC|Reputation")
	void OnDeedCommitted(AActor* Player, ELastNeonDeed Deed, FVector Location);

	/** Postrzegana moralność gracza w regionie (agregat NPC albo cache rdzenia). */
	UFUNCTION(BlueprintPure, Category = "NPC|Reputation")
	float GetPerceivedMorality(const FString& PlayerName, ELastNeonRegion Region) const;

	/** Pełna ocena reputacji gracza w regionie (moralność, ścieżka, pewność, liczby czynów). */
	UFUNCTION(BlueprintPure, Category = "NPC|Reputation")
	FNPCPlayerJudgment GetPerceivedJudgment(const FString& PlayerName, ELastNeonRegion Region) const;

	/** Czy w regionie obowiązuje nagroda za gracza (łowy łowców nagród). */
	UFUNCTION(BlueprintPure, Category = "NPC|Reputation")
	bool IsBountyActive(const FString& PlayerName, ELastNeonRegion Region) const;

	/** Regiony z aktywną nagrodą za gracza. */
	UFUNCTION(BlueprintPure, Category = "NPC|Reputation")
	TArray<ELastNeonRegion> GetBountyRegions(const FString& PlayerName) const;

	/** Pobiera reputację gracza z rdzenia NEON-a (GET /reputation?player=...); offline: model lokalny. */
	UFUNCTION(BlueprintCallable, Category = "NPC|Reputation")
	void FetchReputationFromCore(const FString& PlayerName);

	/** Prawda (FateComponent/rdzeń) zestawiona z reputacją regionu. */
	UFUNCTION(BlueprintPure, Category = "NPC|Reputation")
	FTruthVsReputation GetTruthVsReputation(const FString& PlayerName, ELastNeonRegion Region) const;

	/**
	 * Nazwa konta gracza dla aktora: PlayerState (AccountName), potem
	 * bieżące konto PlayerAccountSubsystem (single-player), na końcu
	 * nazwa aktora. Klucz pamięci NPC i plotek.
	 */
	static FString ResolvePlayerName(const AActor* PlayerActor);

	/** Wszyscy żywi NPC w świecie. */
	UFUNCTION(BlueprintPure, Category = "NPC|Reputation")
	TArray<ANPCCharacter*> GetAllNPCs() const;

	/** NPC regionu (region z pozycji przez WorldMapSubsystem, fallback: HomeRegion NPC). */
	UFUNCTION(BlueprintPure, Category = "NPC|Reputation")
	TArray<ANPCCharacter*> GetNPCsInRegion(ELastNeonRegion Region) const;

	/** Najbliższy żywy strażnik w promieniu (cel alarmu AlertGuards); nullptr = brak. */
	UFUNCTION(BlueprintPure, Category = "NPC|Reputation")
	ANPCCharacter* FindNearestGuard(FVector Location, float SearchRadius) const;

	// --- Zapis stanu NPC (GameMode: SaveGame.NPCStates) ---

	/** Stany wszystkich NPC w świecie do zapisu gry. */
	UFUNCTION(BlueprintCallable, Category = "NPC|Reputation")
	TArray<FNPCSaveState> CollectNPCSaveStates() const;

	/**
	 * Stany wczytane z zapisu: stosowane od razu do NPC w świecie
	 * i trzymane jako oczekujące dla NPC spawnowanych później
	 * (NPCCharacter pyta o nie w BeginPlay).
	 */
	UFUNCTION(BlueprintCallable, Category = "NPC|Reputation")
	void SetPendingNPCSaveStates(const TArray<FNPCSaveState>& States);

	UFUNCTION(BlueprintPure, Category = "NPC|Reputation")
	bool TryGetPendingNPCState(FName NPCId, FNPCSaveState& OutState) const;

private:
	/** Ticker co 5 s: propagacja plotek i kontrola nagród. */
	bool TickReputation(float DeltaTime);
	void PropagateRumors(float NowSessionTime);
	void DeliverRumorHop(FRumor& Rumor, int32 HopIndex);
	void CheckBounty(const FString& PlayerName, ELastNeonRegion Region);

	/** Świadkowie czynu: NPC w promieniu WitnessRadius z linią wzroku do gracza. */
	TArray<ANPCCharacter*> FindWitnesses(AActor* Player, FVector Location) const;
	bool HasLineOfSight(const ANPCCharacter* NPC, const AActor* Target) const;
	ELastNeonRegion GetNPCRegion(const ANPCCharacter* NPC) const;
	ELastNeonRegion GetRegionAt(FVector Location) const;

	/** Zgłoszenie świadka do rdzenia NEON-a (POST /witness). */
	void SendWitnessToCore(const FString& PlayerName, ELastNeonDeed Deed, ELastNeonRegion Region, const ANPCCharacter* Witness);
	void OnWitnessResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void OnReputationResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);

	/** Cache rdzenia świeży (< 120 s sesji) i kompletny dla regionu. */
	bool HasFreshCoreJudgment(const FString& PlayerName, ELastNeonRegion Region) const;
	float GetSessionTime() const;
	FString GetCoreEndpoint() const;

	TArray<FRumor> Rumors;
	int64 NextRumorId = 1;
	TSet<FString> ActiveBountyKeys;
	TMap<FString, FCoreReputationCache> CoreCache;
	TMap<FName, FNPCSaveState> PendingNPCStates;

	float RumorTickAccumulator = 0.0f;
	FTSTicker::FDelegateHandle TickerHandle;

	/** Gracz ostatniego GET /reputation (odpowiedź HTTP trafia do jego cache). */
	FString LastFetchPlayerName;
};
