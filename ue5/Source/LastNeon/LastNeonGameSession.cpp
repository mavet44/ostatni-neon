#include "LastNeonGameSession.h"
#include "LastNeonPlayerState.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

ALastNeonGameSession::ALastNeonGameSession()
{
	// Limit sesji: 64 graczy na serwer dedykowany (zgodnie z DefaultEngine.ini).
	MaxPlayers = 64;
}

void ALastNeonGameSession::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);

	CurrentPlayerCount++;

	FString PlayerLabel = TEXT("(nieznany)");
	if (NewPlayer && NewPlayer->PlayerState)
	{
		PlayerLabel = NewPlayer->PlayerState->GetPlayerName();
		if (const ALastNeonPlayerState* LastNeonState = Cast<ALastNeonPlayerState>(NewPlayer->PlayerState))
		{
			if (!LastNeonState->AccountName.IsEmpty())
			{
				PlayerLabel = LastNeonState->AccountName;
			}
		}
	}

	UE_LOG(LogTemp, Log, TEXT("LastNeon sesja '%s': gracz '%s' dołączył (%d/%d)."),
		*ServerName, *PlayerLabel, CurrentPlayerCount, MaxPlayers);
}

void ALastNeonGameSession::PostLogout(APlayerController* Exiting)
{
	FString PlayerLabel = TEXT("(nieznany)");
	if (Exiting && Exiting->PlayerState)
	{
		PlayerLabel = Exiting->PlayerState->GetPlayerName();
	}

	CurrentPlayerCount = FMath::Max(0, CurrentPlayerCount - 1);

	UE_LOG(LogTemp, Log, TEXT("LastNeon sesja '%s': gracz '%s' opuścił grę (%d/%d)."),
		*ServerName, *PlayerLabel, CurrentPlayerCount, MaxPlayers);

	Super::PostLogout(Exiting);
}

bool ALastNeonGameSession::CanServerTravel(const FString& URL, FString& ErrorMessage)
{
	if (!Super::CanServerTravel(URL, ErrorMessage))
	{
		return false;
	}

	// Travel tylko na mapę świata Meta Universum (region rozróżnia opcja URL).
	if (!URL.StartsWith(WorldMapPath))
	{
		ErrorMessage = FString::Printf(TEXT("LastNeon: travel dozwolony tylko na mapę świata %s (otrzymano: %s)."), *WorldMapPath, *URL);
		return false;
	}

	// Jeśli URL niesie opcję Region, musi to być znany region.
	const FString RegionOption = UGameplayStatics::ParseOption(URL, TEXT("Region"));
	if (!RegionOption.IsEmpty())
	{
		ELastNeonRegion ParsedRegion;
		if (!ParseRegionOption(URL, ParsedRegion))
		{
			ErrorMessage = FString::Printf(TEXT("LastNeon: nieznany region '%s' w URL travela."), *RegionOption);
			return false;
		}
	}

	return true;
}

void ALastNeonGameSession::TravelToRegion(ELastNeonRegion Region)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		// Travel sesji inicjuje wyłącznie serwer/listen-host.
		UE_LOG(LogTemp, Warning, TEXT("LastNeon: TravelToRegion odrzucony — tylko serwer może przenieść sesję."));
		return;
	}

	const FString URL = GetRegionTravelURL(Region);
	UE_LOG(LogTemp, Log, TEXT("LastNeon: travel sesji do regionu %s (%s), graczy: %d."),
		*GetLastNeonRegionDisplayName(Region), *URL, CurrentPlayerCount);

	World->ServerTravel(URL);
}

FString ALastNeonGameSession::GetRegionTravelURL(ELastNeonRegion Region) const
{
	// Nazwa enuma jako opcja URL (np. Krakow) — stabilna i czytelna w logach.
	const FString RegionName = StaticEnum<ELastNeonRegion>()->GetNameStringByValue(static_cast<int64>(Region));
	return FString::Printf(TEXT("%s?Region=%s"), *WorldMapPath, *RegionName);
}

bool ALastNeonGameSession::ParseRegionOption(const FString& Options, ELastNeonRegion& OutRegion)
{
	const FString RegionName = UGameplayStatics::ParseOption(Options, TEXT("Region"));
	if (RegionName.IsEmpty())
	{
		return false;
	}

	const int64 Value = StaticEnum<ELastNeonRegion>()->GetValueByNameString(RegionName);
	if (Value == INDEX_NONE)
	{
		return false;
	}

	OutRegion = static_cast<ELastNeonRegion>(Value);
	return true;
}
