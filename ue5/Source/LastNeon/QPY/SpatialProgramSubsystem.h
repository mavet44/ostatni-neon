#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Interfaces/IHttpRequest.h"
#include "QPY/QPYTypes.h"
#include "SpatialProgramSubsystem.generated.h"

class AQPYNodeActor;
class AQPYEdgeActor;
class UNeonWorldSubsystem;
class UQBRAINSubsystem;
class UWorldMapSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnQPYProgramUpdated, bool, bFromCore);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnQPYEvaluationUpdated, FQPYEvaluation, Evaluation);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnQPYConflictsUpdated);

/**
 * QPY SPATIAL — przestrzenny program NEON-a w UE5.
 *
 * Definicja Wiktora: „QPY SPATIAL — koncepcja programowania przestrzennego,
 * w którym algorytmy i polecenia są rozmieszczane geometrycznie, zamiast
 * występować wyłącznie jako liniowy tekst."
 *
 * Podsystem przechowuje graf węzłów i krawędzi NEON-a, wizualizuje go
 * jako świecące struktury geometryczne nad regionami, ewaluuje pola
 * dla pozycji gracza i czasu Q-BRAIN 4D oraz przekazuje polecenia do
 * systemów gry: sejsmiki, pogody, zadań losu i migracji stworzeń.
 *
 * Źródło prawdy: rdzeń NEON-a (GET /qpy/program, POST /qpy/evaluate).
 * Bez rdzenia działa lokalny program startowy o tej samej geometrii.
 * Edycja węzłów jest mocą admina Marcusa: stawianie węzła w świecie
 * jest programowaniem NEON-a gestem w przestrzeni.
 */
UCLASS()
class LASTNEON_API USpatialProgramSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QPY|Visualization")
	TSubclassOf<AQPYNodeActor> NodeActorClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QPY|Visualization")
	TSubclassOf<AQPYEdgeActor> EdgeActorClass;

	/** Czy program przestrzenny jest widoczny w świecie (struktury NEON-a). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QPY|Visualization")
	bool bVisualizationVisible = true;

	/** Etykiety węzłów — tryb admina Marcusa. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QPY|Admin")
	bool bLabelsVisible = false;

	/** Okresowa ewaluacja przy graczu (sekundy). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QPY")
	float PlayerEvaluationInterval = 5.0f;

	UPROPERTY(BlueprintReadOnly, Category = "QPY")
	TArray<FQPYProgram> Programs;

	UPROPERTY(BlueprintReadOnly, Category = "QPY")
	TArray<FQPYNode> Nodes;

	UPROPERTY(BlueprintReadOnly, Category = "QPY")
	TArray<FQPYEdge> Edges;

	UPROPERTY(BlueprintReadOnly, Category = "QPY")
	TArray<FQPYConflict> Conflicts;

	UPROPERTY(BlueprintReadOnly, Category = "QPY")
	FQPYEvaluation LastEvaluation;

	UPROPERTY(BlueprintReadOnly, Category = "QPY")
	bool bProgramFromCore = false;

	UPROPERTY(BlueprintAssignable, Category = "QPY")
	FOnQPYProgramUpdated OnProgramUpdated;

	UPROPERTY(BlueprintAssignable, Category = "QPY")
	FOnQPYEvaluationUpdated OnEvaluationUpdated;

	UPROPERTY(BlueprintAssignable, Category = "QPY")
	FOnQPYConflictsUpdated OnConflictsUpdated;

	/** Pobiera graf QPY z rdzenia; bez rdzenia zostawia program lokalny. */
	UFUNCTION(BlueprintCallable, Category = "QPY")
	void RequestProgramFromCore();

	/** Ewaluacja QPY dla pozycji (rdzeń albo lokalny silnik pól). */
	UFUNCTION(BlueprintCallable, Category = "QPY")
	FQPYEvaluation EvaluateAtLocation(FVector Location, FQPYEvaluationContext Context);

	/** Ewaluacja przy graczu i zastosowanie poleceń zadań do jego QuestComponent. */
	UFUNCTION(BlueprintCallable, Category = "QPY")
	FQPYEvaluation EvaluateForPlayer(AActor* Player);

	/** Ewaluacja po czynie gracza: czas Q-BRAIN + geometria losu przy Domu NEON-a. */
	UFUNCTION(BlueprintCallable, Category = "QPY")
	void EvaluatePlayerDeed(AActor* Player, ELastNeonDeed Deed, float MoralityScore);

	/** Lokalny silnik QPY: pola, propagacja po krawędziach, hamowanie, konflikty. */
	UFUNCTION(BlueprintCallable, Category = "QPY")
	FQPYEvaluation EvaluateLocal(FVector Location, ELastNeonRegion Region, FQPYEvaluationContext Context) const;

	UFUNCTION(BlueprintPure, Category = "QPY")
	FQPYQBRAINTimeContext GetQBRAINTimeContext(ELastNeonRegion Region) const;

	UFUNCTION(BlueprintPure, Category = "QPY")
	bool FindNode(FName NodeId, FQPYNode& OutNode) const;

	UFUNCTION(BlueprintPure, Category = "QPY")
	float GetFieldStrengthAt(FName NodeId, FVector Location) const;

	// --- Integracja: sejsmika ---
	/** Mnożnik harmonogramu z pola sejsmicznego QPY; 0 w regionie bezpiecznym. */
	UFUNCTION(BlueprintPure, Category = "QPY|Seismic")
	float GetSeismicScheduleMultiplier(ELastNeonRegion Region) const;

	/** Czy bramka silnych wstrząsów QPY jest otwarta (aktywność + prognoza Q-BRAIN). */
	UFUNCTION(BlueprintPure, Category = "QPY|Seismic")
	bool IsStrongQuakeGateOpen(ELastNeonRegion Region) const;

	/** Czy QPY zezwala na zniszczenia sejsmiczne w regionie (pola ochronne wygrywają). */
	UFUNCTION(BlueprintPure, Category = "QPY|Seismic")
	bool IsSeismicDestructionAllowed(ELastNeonRegion Region) const;

	// --- Integracja: pogoda ---
	/** Wagi pogody z pól QPY nad regionem (Clear/Rain/Snow/NeonStorm). */
	UFUNCTION(BlueprintPure, Category = "QPY|Weather")
	TMap<FName, float> GetWeatherWeights(ELastNeonRegion Region) const;

	UFUNCTION(BlueprintPure, Category = "QPY|Weather")
	float GetWeatherWeight(ELastNeonRegion Region, FName WeatherName) const;

	// --- Integracja: migracja stworzeń ---
	/** Następny punkt trasy migracji gatunku dla pozycji stworzenia. */
	UFUNCTION(BlueprintPure, Category = "QPY|Migration")
	bool GetMigrationWaypoint(const FString& SpeciesName, FVector CurrentLocation, FVector& OutWaypoint) const;

	UFUNCTION(BlueprintPure, Category = "QPY|Migration")
	bool IsMigrationRouteActive(const FString& SpeciesName, FVector CurrentLocation) const;

	// --- Admin Marcus: programowanie gestem w przestrzeni ---
	UFUNCTION(BlueprintCallable, Category = "QPY|Admin")
	void SetVisualizationVisible(bool bVisible);

	UFUNCTION(BlueprintCallable, Category = "QPY|Admin")
	void SetLabelsVisible(bool bVisible);

	/** Stawia węzeł w świecie i zapisuje go w rdzeniu NEON-a (POST /qpy/node). */
	UFUNCTION(BlueprintCallable, Category = "QPY|Admin")
	bool AdminAddNodeAtLocation(FVector Location, EQPYNodeType Type, EQPYDomain Domain, float FieldRadiusCm, FString Command);

	/** Łączy dwa węzły krawędzią przepływu decyzji (POST /qpy/edge). */
	UFUNCTION(BlueprintCallable, Category = "QPY|Admin")
	bool AdminConnectNodes(FName FromNode, FName ToNode, EQPYEdgeType Type);

	UFUNCTION(BlueprintCallable, Category = "QPY|Admin")
	void RequestConflictsFromCore();

	UFUNCTION(BlueprintPure, Category = "QPY|Admin")
	FString GetAdminStatusText() const;

private:
	UNeonWorldSubsystem* GetNeon() const;
	UQBRAINSubsystem* GetQBRAIN() const;
	UWorldMapSubsystem* GetWorldMap() const;
	FString GetCoreEndpoint() const;
	bool IsAdminPlayer() const;

	void BuildLocalProgram();
	void AddProgram(FName Id, const FString& Name, EQPYDomain Domain, const FString& Description);
	void AddNode(const FQPYNode& Node);
	void AddEdge(FName Id, FName ProgramId, FName FromNode, FName ToNode, EQPYEdgeType Type, float Weight = 1.0f);
	FVector RegionCenterCm(ELastNeonRegion Region) const;
	FVector NeonHouseCm() const;

	void RebuildVisualization();
	void DestroyVisualization();
	void RefreshVisualizationActivity(const FQPYEvaluation& Evaluation);
	void PlayerEvaluationTick();
	void ApplyEvaluationToPlayer(const FQPYEvaluation& Evaluation, AActor* Player);
	TArray<FQPYConflict> DetectConflicts() const;
	void RecalculateConflicts();

	void SendGet(const FString& Path, void (USpatialProgramSubsystem::*Callback)(FHttpRequestPtr, FHttpResponsePtr, bool));
	void SendPostJson(const FString& Path, const FString& Body, void (USpatialProgramSubsystem::*Callback)(FHttpRequestPtr, FHttpResponsePtr, bool));
	void OnProgramResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void OnEvaluateResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void OnNodeResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void OnEdgeResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void OnConflictsResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);

	UFUNCTION()
	void HandleQBRAINForecastUpdated(FQBRAINForecast Forecast);

	UFUNCTION()
	void HandleQBRAINProjectionUpdated(FQBRAINVariantProjection Projection);

	UFUNCTION()
	void HandleNeonWorldEvent(FNeonWorldEvent Event);

	bool ParseProgramJson(const FString& Json);
	bool ParseEvaluationJson(const FString& Json, FQPYEvaluation& OutEvaluation) const;
	bool ParseConflictsJson(const FString& Json, TArray<FQPYConflict>& OutConflicts) const;
	FQPYNode ParseNodeJson(const TSharedPtr<FJsonObject>& Object) const;
	FQPYEdge ParseEdgeJson(const TSharedPtr<FJsonObject>& Object) const;
	FQPYConflict ParseConflictJson(const TSharedPtr<FJsonObject>& Object) const;
	FQPYCommand ParseCommandJson(const TSharedPtr<FJsonObject>& Object) const;

	float FieldStrength(const FQPYNode& Node, const FVector& Location) const;
	float DistanceToPolyline2D(const FVector& Location, const TArray<FVector>& Points) const;
	bool IsTimeWindowActive(const FQPYNode& Node, const FQPYQBRAINTimeContext& TimeContext) const;
	bool IsConditionActive(const FQPYNode& Node, ELastNeonRegion Region, const FQPYEvaluationContext& Context, const FQPYQBRAINTimeContext& TimeContext) const;
	FQPYCommand MakeCommand(const FQPYNode& Node, float Strength, float Signal, ELastNeonRegion Region) const;
	FQPYEvaluationContext BuildPlayerContext(AActor* Player) const;
	void RequestEvaluateFromCore(FVector Location, ELastNeonRegion Region, const FQPYEvaluationContext& Context);

	static ELastNeonRegion RegionFromName(const FString& Name);
	static FString RegionToName(ELastNeonRegion Region);
	static EQPYNodeType NodeTypeFromName(const FString& Name);
	static FString NodeTypeToName(EQPYNodeType Type);
	static EQPYDomain DomainFromName(const FString& Name);
	static FString DomainToName(EQPYDomain Domain);
	static EQPYFieldShape FieldShapeFromName(const FString& Name);
	static FString FieldShapeToName(EQPYFieldShape Shape);
	static EQPYEdgeType EdgeTypeFromName(const FString& Name);
	static FString EdgeTypeToName(EQPYEdgeType Type);
	static EFatePath FatePathFromName(const FString& Name);
	static FString FatePathToName(EFatePath Path);
	static FVector ParsePositionMeters(const TSharedPtr<FJsonObject>& Object);
	static TArray<FVector> ParseWaypointsMeters(const TArray<TSharedPtr<FJsonValue>>& Values);

	TMap<FName, TObjectPtr<AQPYNodeActor>> NodeActors;
	TMap<FName, TObjectPtr<AQPYEdgeActor>> EdgeActors;
	TArray<TObjectPtr<AQPYEdgeActor>> PathActors;
	FTimerHandle PlayerEvaluationTimer;
	int32 AdminNodeCounter = 0;
	int32 AdminEdgeCounter = 0;
	bool bQBRAINBound = false;
	bool bNeonBound = false;
	FQPYEvaluationContext PendingEvaluationContext;
	FVector PendingEvaluationLocation = FVector::ZeroVector;
	TWeakObjectPtr<AActor> PendingEvaluationPlayer;
};
