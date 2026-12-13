#include "LastNeonPlayerController.h"
#include "PlayerAccountSubsystem.h"
#include "NeonWorldSubsystem.h"
#include "Seismic/SeismicSubsystem.h"
#include "QPY/SpatialProgramSubsystem.h"
#include "Kismet/GameplayStatics.h"

bool ALastNeonPlayerController::IsAdminPlayer() const
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UPlayerAccountSubsystem* Accounts = GI->GetSubsystem<UPlayerAccountSubsystem>())
		{
			return Accounts->IsAdmin();
		}
	}
	return false;
}

bool ALastNeonPlayerController::ParseRegionName(const FString& RegionName, ELastNeonRegion& OutRegion) const
{
	const int64 Value = StaticEnum<ELastNeonRegion>()->GetValueByNameString(RegionName);
	if (Value == INDEX_NONE)
	{
		return false;
	}
	OutRegion = static_cast<ELastNeonRegion>(Value);
	return true;
}

USpatialProgramSubsystem* ALastNeonPlayerController::GetQPY() const
{
	if (UWorld* World = GetWorld())
	{
		return World->GetSubsystem<USpatialProgramSubsystem>();
	}
	return nullptr;
}

void ALastNeonPlayerController::NeonEarthquake(FString RegionName, float Magnitude)
{
	if (!IsAdminPlayer())
	{
		UE_LOG(LogTemp, Warning, TEXT("NeonEarthquake: tylko admin Marcus może wywoływać trzęsienia ziemi."));
		return;
	}

	ELastNeonRegion Region;
	if (!ParseRegionName(RegionName, Region))
	{
		UE_LOG(LogTemp, Warning, TEXT("NeonEarthquake: nieznany region '%s'. Użyj: BielskoBiala, Krakow, Wroclaw, Warszawa, Gdansk."), *RegionName);
		return;
	}

	UWorld* World = GetWorld();
	USeismicSubsystem* Seismic = World ? World->GetSubsystem<USeismicSubsystem>() : nullptr;
	if (!Seismic)
	{
		UE_LOG(LogTemp, Warning, TEXT("NeonEarthquake: brak podsystemu sejsmicznego."));
		return;
	}

	// Księga odpowiedzialności: oznacz wstrząs jako komendę admina,
	// by wpis decyzji miał źródło admin_command i wykonawcę Marcusa.
	UNeonWorldSubsystem* Neon = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UNeonWorldSubsystem>() : nullptr;
	if (Neon)
	{
		Neon->MarkNextEarthquakeAsAdminCommand(Region);
	}

	// Moc admina nie omija reguły świata: trzęsienia tylko w regionach sejsmicznych.
	if (!Seismic->AdminTriggerEarthquake(Region, FMath::Clamp(Magnitude, 1.0f, 9.0f)))
	{
		if (Neon)
		{
			Neon->ClearPendingAdminEarthquake();
		}
		UE_LOG(LogTemp, Warning, TEXT("NeonEarthquake: region %s jest bezpieczny sejsmicznie — trzęsienie odrzucone."), *RegionName);
	}
}

void ALastNeonPlayerController::NeonSeismicStatus()
{
	if (!IsAdminPlayer())
	{
		return;
	}

	UGameInstance* GI = GetGameInstance();
	UNeonWorldSubsystem* Neon = GI ? GI->GetSubsystem<UNeonWorldSubsystem>() : nullptr;
	if (!Neon)
	{
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("=== Sejsmika Meta Universum (pokolenie %d) ==="), Neon->WorldGeneration);
	for (int32 i = 0; i <= static_cast<int32>(ELastNeonRegion::Gdansk); ++i)
	{
		const ELastNeonRegion Region = static_cast<ELastNeonRegion>(i);
		const int32 Activity = Neon->GetSeismicActivity(Region);
		UE_LOG(LogTemp, Log, TEXT("%s: aktywność %d/10 (%s)"),
			*GetLastNeonRegionDisplayName(Region), Activity,
			Activity > 0 ? TEXT("strefa sejsmiczna") : TEXT("bezpieczny"));
	}
}

void ALastNeonPlayerController::NeonQPYShow()
{
	if (!IsAdminPlayer()) return;
	if (USpatialProgramSubsystem* QPY = GetQPY())
	{
		QPY->SetVisualizationVisible(true);
		QPY->SetLabelsVisible(true);
		UE_LOG(LogTemp, Log, TEXT("QPY SPATIAL: program NEON-a widoczny w świecie."));
	}
}

void ALastNeonPlayerController::NeonQPYHide()
{
	if (!IsAdminPlayer()) return;
	if (USpatialProgramSubsystem* QPY = GetQPY())
	{
		QPY->SetVisualizationVisible(false);
		UE_LOG(LogTemp, Log, TEXT("QPY SPATIAL: wizualizacja ukryta; program nadal działa."));
	}
}

void ALastNeonPlayerController::NeonQPYEvaluate()
{
	if (!IsAdminPlayer()) return;
	USpatialProgramSubsystem* QPY = GetQPY();
	APawn* Pawn = GetPawn();
	if (!QPY || !Pawn) return;
	const FQPYEvaluation Evaluation = QPY->EvaluateForPlayer(Pawn);
	UE_LOG(LogTemp, Log, TEXT("%s"), *Evaluation.Summary);
	for (const FQPYCommand& Command : Evaluation.Commands)
	{
		UE_LOG(LogTemp, Log, TEXT("QPY polecenie: %s -> %s (siła %.2f, sygnał %.2f)"),
			*Command.NodeId.ToString(), *Command.Command, Command.Strength, Command.Signal);
	}
}

void ALastNeonPlayerController::NeonQPYAddNode(FString NodeType, FString Domain, float RadiusMeters)
{
	if (!IsAdminPlayer()) return;
	USpatialProgramSubsystem* QPY = GetQPY();
	APawn* Pawn = GetPawn();
	if (!QPY || !Pawn) return;

	const int64 TypeValue = StaticEnum<EQPYNodeType>()->GetValueByNameString(NodeType);
	const int64 DomainValue = StaticEnum<EQPYDomain>()->GetValueByNameString(Domain);
	if (TypeValue == INDEX_NONE || DomainValue == INDEX_NONE)
	{
		UE_LOG(LogTemp, Warning, TEXT("NeonQPYAddNode: nieznany typ '%s' albo domena '%s'."), *NodeType, *Domain);
		return;
	}
	const FVector Location = Pawn->GetActorLocation() + FVector(0.0f, 0.0f, 300.0f);
	const bool bAdded = QPY->AdminAddNodeAtLocation(
		Location,
		static_cast<EQPYNodeType>(TypeValue),
		static_cast<EQPYDomain>(DomainValue),
		FMath::Clamp(RadiusMeters, 1.0f, 3750.0f) * 100.0f,
		FString());
	UE_LOG(LogTemp, Log, TEXT("QPY SPATIAL: węzeł %s w miejscu Marcusa (%s, %s)."),
		bAdded ? TEXT("postawiony") : TEXT("odrzucony"), *NodeType, *Domain);
}

void ALastNeonPlayerController::NeonQPYConnect(FString FromNode, FString ToNode)
{
	if (!IsAdminPlayer()) return;
	if (USpatialProgramSubsystem* QPY = GetQPY())
	{
		const bool bConnected = QPY->AdminConnectNodes(FName(*FromNode), FName(*ToNode), EQPYEdgeType::DecisionFlow);
		UE_LOG(LogTemp, Log, TEXT("QPY SPATIAL: krawędź %s -> %s %s."),
			*FromNode, *ToNode, bConnected ? TEXT("utworzona") : TEXT("odrzucona"));
	}
}

void ALastNeonPlayerController::NeonQPYConflicts()
{
	if (!IsAdminPlayer()) return;
	if (USpatialProgramSubsystem* QPY = GetQPY())
	{
		QPY->RequestConflictsFromCore();
		UE_LOG(LogTemp, Log, TEXT("=== QPY SPATIAL: konflikty pól (%d) ==="), QPY->Conflicts.Num());
		for (const FQPYConflict& Conflict : QPY->Conflicts)
		{
			UE_LOG(LogTemp, Warning, TEXT("[%s] %s Rekomendacja: %s Rozstrzygnięcie: %s"),
				*Conflict.Severity, *Conflict.Description, *Conflict.Recommendation, *Conflict.Resolution);
		}
	}
}

void ALastNeonPlayerController::NeonQPYStatus()
{
	if (!IsAdminPlayer()) return;
	if (USpatialProgramSubsystem* QPY = GetQPY())
	{
		UE_LOG(LogTemp, Log, TEXT("%s"), *QPY->GetAdminStatusText());
	}
}
