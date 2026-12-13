#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "NPC/NPCTypes.h"
#include "NPCAIController.generated.h"

class ANPCCharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnNPCStateChanged, ANPCCharacter*, NPC, ENPCState, NewState);

/**
 * AI NPC Last Neon (etap 7): zachowanie wynika z psychologii NPC
 * i oceny moralności gracza (NPCPsychologyComponent::DecideReaction).
 *
 * Czysty gracz: pomoc (podejście, gest, leczenie medyka) i rozmowa.
 * Neutralny: rozmowa z uprzejmą ostrożnością. Winny: ucieczka,
 * odmowa handlu, alarm straży (bieg do strażnika albo krzyk),
 * konfrontacja (podejście na 300 cm, gest PointAt, żądanie odejścia;
 * atak gracza = obrona) albo polowanie łowcy nagród przy aktywnej
 * nagrodzie regionu (ReputationSubsystem::IsBountyActive).
 * Zaatakowany NPC broni się, a przy niskim zdrowiu i wysokiej
 * strachliwości ucieka. Bez gracza w zasięgu: praca wokół domu.
 *
 * Decyzje zapadają co 0.25 s (timer, jak u neonowego wilka), ruch przez
 * MoveToLocation/MoveToActor. WYMAGA NavMeshBoundsVolume na poziomie —
 * bez navmesha NPC nie znajdzie drogi do gracza, strażnika ani domu.
 */
UCLASS()
class LASTNEON_API ANPCAIController : public AAIController
{
	GENERATED_BODY()

public:
	ANPCAIController();

	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	UPROPERTY(BlueprintReadOnly, Category = "NPCAI")
	ENPCState CurrentState = ENPCState::Work;

	UPROPERTY(BlueprintAssignable, Category = "NPCAI")
	FOnNPCStateChanged OnNPCStateChanged;

	/** Promień percepcji gracza (dystans + linia wzroku). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPCAI")
	float SightRadius = 2200.0f;

	/** Zasięg rozmowy: NPC zwraca się do gracza i rozmawia. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPCAI")
	float TalkRange = 450.0f;

	/** Dystans konfrontacji: NPC podchodzi na 300 cm i żąda odejścia. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPCAI")
	float ConfrontRange = 300.0f;

	/** Dystans pomocy: NPC podchodzi do czystego gracza na tę odległość. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPCAI")
	float HelpRange = 240.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPCAI")
	float AttackRange = 170.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPCAI")
	float AttackCooldown = 1.2f;

	/** Promień pracy wokół domu (punkty pracy / wędrówka). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPCAI")
	float WorkRadius = 650.0f;

	/** Promień szukania strażnika przy alarmie; brak strażnika = krzyk. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPCAI")
	float GuardSearchRadius = 6000.0f;

	/** Udział zdrowia, poniżej którego strachliwy NPC ucieka z obrony. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPCAI")
	float FleeHealthPercent = 0.25f;

	/** Sekundy cierpliwości konfrontacji: gracz, który nie odchodzi, eskaluje sytuację. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPCAI")
	float ConfrontPatienceSeconds = 8.0f;

private:
	void DecisionTick();
	void SetState(ENPCState NewState);
	void ApplyStateSpeed();

	/** Najbliższy gracz w świecie (GameState PlayerArray; fallback: gracz 0). */
	AActor* FindNearestPlayer() const;

	/** Percepcja: dystans + linia wzroku (trace ECC_Visibility). */
	bool CanPerceivePlayer(AActor* Player) const;

	/** Region bieżący NPC (WorldMapSubsystem; fallback: HomeRegion). */
	ELastNeonRegion GetCurrentRegion() const;

	void FaceActor(AActor* Target);
	void PlayGestureThrottled(ENPCGesture Gesture, float CooldownSeconds);
	void PickWorkTarget();
	void TryStrike(AActor* Target);
	void TryHealPlayer(AActor* Player);

	void WorkTick(float Now);
	void TalkTick(AActor* Player, float PlayerDistance, bool bApproach);
	void HelpTick(AActor* Player, float PlayerDistance, float Now);
	void FleeTick(AActor* Threat);
	void AlertTick(AActor* Player, const FString& PlayerName);
	void ConfrontTick(AActor* Player, float PlayerDistance, float Now);
	void DefendTick(AActor* Target, float TargetDistance);
	void HuntTick(AActor* Player, float PlayerDistance, bool bSeesPlayer);
	void RefuseTradeTick(AActor* Player, float PlayerDistance);

	TWeakObjectPtr<ANPCCharacter> NPC;
	FVector WorkTarget = FVector::ZeroVector;
	bool bHasWorkTarget = false;
	float WorkPauseEndTime = 0.0f;
	float LastStrikeTime = -1000.0f;
	float LastHealTime = -1000.0f;
	float LastGestureTime = -1000.0f;
	float ConfrontStartTime = -1000.0f;
	bool bStateGesturePlayed = false;
	bool bAlertDelivered = false;
	bool bShouted = false;

	FTimerHandle DecisionTimer;
};
