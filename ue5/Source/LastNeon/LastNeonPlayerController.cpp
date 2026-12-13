#include "LastNeonPlayerController.h"
#include "PlayerAccountSubsystem.h"
#include "NeonWorldSubsystem.h"
#include "Seismic/SeismicSubsystem.h"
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
