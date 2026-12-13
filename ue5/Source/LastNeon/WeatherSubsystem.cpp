#include "WeatherSubsystem.h"
#include "NeonWorldSubsystem.h"
#include "QBRAIN/QBRAINSubsystem.h"
#include "QPY/SpatialProgramSubsystem.h"
#include "LastNeonCharacter.h"
#include "SurvivalComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

void UWeatherSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (UQBRAINSubsystem* QBRAIN = GetQBRAIN())
	{
		QBRAIN->OnForecastUpdated.AddDynamic(this, &UWeatherSubsystem::HandleQBRAINForecastUpdated);
	}
	if (USpatialProgramSubsystem* QPY = GetQPY())
	{
		QPY->OnEvaluationUpdated.AddDynamic(this, &UWeatherSubsystem::HandleQPYEvaluationUpdated);
	}

	LastWeatherDate = FDateTime::Now().GetDate();
	RefreshDailyWeather();

	// Okresowy wpływ pogody na gracza + efekty FX + wykrywanie nowego dnia.
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(WeatherTimer, this, &UWeatherSubsystem::WeatherTick, 5.0f, true);
	}
}

void UWeatherSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(WeatherTimer);
	}
	if (UQBRAINSubsystem* QBRAIN = GetQBRAIN())
	{
		QBRAIN->OnForecastUpdated.RemoveDynamic(this, &UWeatherSubsystem::HandleQBRAINForecastUpdated);
	}
	if (USpatialProgramSubsystem* QPY = GetQPY())
	{
		QPY->OnEvaluationUpdated.RemoveDynamic(this, &UWeatherSubsystem::HandleQPYEvaluationUpdated);
	}
	Super::Deinitialize();
}

bool UWeatherSubsystem::IsNeonStormForcedByEvent() const
{
	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GameInstance = World->GetGameInstance())
		{
			if (UNeonWorldSubsystem* Neon = GameInstance->GetSubsystem<UNeonWorldSubsystem>())
			{
				return Neon->TodaysEvent.Title == TEXT("Burza neonowa");
			}
		}
	}
	return false;
}

UQBRAINSubsystem* UWeatherSubsystem::GetQBRAIN() const
{
	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GameInstance = World->GetGameInstance())
		{
			return GameInstance->GetSubsystem<UQBRAINSubsystem>();
		}
	}
	return nullptr;
}

USpatialProgramSubsystem* UWeatherSubsystem::GetQPY() const
{
	if (UWorld* World = GetWorld())
	{
		return World->GetSubsystem<USpatialProgramSubsystem>();
	}
	return nullptr;
}

void UWeatherSubsystem::HandleQBRAINForecastUpdated(FQBRAINForecast Forecast)
{
	// Nowa prognoza Q-BRAIN może zmienić wagi pogody bieżącego dnia.
	RefreshDailyWeather();
}

void UWeatherSubsystem::HandleQPYEvaluationUpdated(FQPYEvaluation Evaluation)
{
	// Nowa ewaluacja QPY może zmienić pola pogody regionu gracza.
	if (Evaluation.Region == PlayerRegion)
	{
		RefreshDailyWeather();
	}
}

ELastNeonWeather UWeatherSubsystem::ComputeDailyWeather() const
{
	// Wydarzenie NEON-a ma pierwszeństwo nad losowaniem.
	if (IsNeonStormForcedByEvent())
	{
		return ELastNeonWeather::NeonStorm;
	}

	// Seed z daty (przesunięty względem strumienia wydarzeń NEON-a,
	// żeby pogoda i wydarzenie nie były skorelowane).
	const FDateTime Now = FDateTime::Now();
	FRandomStream Stream(Now.GetYear() * 372 + Now.GetMonth() * 31 + Now.GetDay() + 104729);

	// Q-BRAIN 4D dostarcza prawdopodobieństw w zmiennej czasu t;
	// QPY SPATIAL mnoży je przez pola pogodowe regionu gracza.
	// Wybór pozostaje deterministyczny dla daty, a wydarzenie NEON-a
	// nadal ma pierwszeństwo (obsłużone powyżej).
	float ClearProbability = 0.5f;
	float RainProbability = 0.3f;
	float SnowProbability = 0.05f;
	float NeonStormProbability = 0.15f;

	bool bHasQBRAINForecast = false;
	if (UQBRAINSubsystem* QBRAIN = GetQBRAIN())
	{
		const FQBRAINWeatherForecast Forecast = QBRAIN->GetWeatherForecast();
		if (Forecast.bAvailable)
		{
			ClearProbability = Forecast.ClearProbability;
			RainProbability = Forecast.RainProbability;
			SnowProbability = Forecast.SnowProbability;
			NeonStormProbability = Forecast.NeonStormProbability;
			bHasQBRAINForecast = true;
		}
	}
	if (!bHasQBRAINForecast)
	{
		const int32 Month = Now.GetMonth();
		const bool bWinter = Month == 12 || Month == 1 || Month == 2;
		const bool bSummer = Month >= 6 && Month <= 8;
		if (bWinter)
		{
			ClearProbability = 0.40f;
			RainProbability = 0.15f;
			SnowProbability = 0.40f;
			NeonStormProbability = 0.05f;
		}
		else if (bSummer)
		{
			ClearProbability = 0.55f;
			RainProbability = 0.30f;
			SnowProbability = 0.0f;
			NeonStormProbability = 0.15f;
		}
	}

	if (USpatialProgramSubsystem* QPY = GetQPY())
	{
		const TMap<FName, float> Weights = QPY->GetWeatherWeights(PlayerRegion);
		ClearProbability *= Weights.FindRef(TEXT("Clear"), 1.0f);
		RainProbability *= Weights.FindRef(TEXT("Rain"), 1.0f);
		SnowProbability *= Weights.FindRef(TEXT("Snow"), 1.0f);
		NeonStormProbability *= Weights.FindRef(TEXT("NeonStorm"), 1.0f);
	}

	const float Total = ClearProbability + RainProbability + SnowProbability + NeonStormProbability;
	if (Total <= 0.0f)
	{
		return ELastNeonWeather::Clear;
	}
	const float Roll01 = Stream.FRand() * Total;
	float Cumulative = ClearProbability;
	if (Roll01 < Cumulative) return ELastNeonWeather::Clear;
	Cumulative += RainProbability;
	if (Roll01 < Cumulative) return ELastNeonWeather::Rain;
	Cumulative += SnowProbability;
	if (Roll01 < Cumulative) return ELastNeonWeather::Snow;
	return ELastNeonWeather::NeonStorm;
}

void UWeatherSubsystem::RefreshDailyWeather()
{
	SetWeather(ComputeDailyWeather());
}

void UWeatherSubsystem::SetWeather(ELastNeonWeather NewWeather)
{
	if (NewWeather == CurrentWeather)
	{
		return;
	}
	const ELastNeonWeather OldWeather = CurrentWeather;
	CurrentWeather = NewWeather;
	OnWeatherChanged.Broadcast(OldWeather, NewWeather);
}

float UWeatherSubsystem::GetTemperature(ELastNeonRegion Region) const
{
	// Bazowa temperatura miesiąca (klimat Polski, czwarty wymiar = prawdziwa data).
	static const float MonthBase[12] = { -2.0f, 0.0f, 4.0f, 9.0f, 14.0f, 17.0f, 19.0f, 19.0f, 14.0f, 9.0f, 4.0f, 0.0f };
	const FDateTime Now = FDateTime::Now();
	float Temperature = MonthBase[FMath::Clamp(Now.GetMonth() - 1, 0, 11)];

	// Korekta regionu: góry chłodniej, zachód i wybrzeże cieplej,
	// wschód i pojezierze chłodniej (klimat Polski, etap 4: 19 regionów).
	switch (Region)
	{
	case ELastNeonRegion::BielskoBiala: Temperature -= 1.5f; break; // Beskidy/Tatry
	case ELastNeonRegion::Rzeszow:		Temperature -= 1.0f; break; // Bieszczady
	case ELastNeonRegion::Kielce:		Temperature -= 0.5f; break; // wyżyny świętokrzyskie
	case ELastNeonRegion::Bialystok:	Temperature -= 1.5f; break; // wschód, puszcza
	case ELastNeonRegion::Olsztyn:		Temperature -= 1.0f; break; // Mazury
	case ELastNeonRegion::Lublin:		Temperature -= 0.5f; break;
	case ELastNeonRegion::Wroclaw:		Temperature += 1.0f; break;
	case ELastNeonRegion::ZielonaGora:	Temperature += 1.0f; break;
	case ELastNeonRegion::Szczecin:		Temperature += 0.5f; break; // wybrzeże
	case ELastNeonRegion::Poznan:		Temperature += 0.5f; break;
	case ELastNeonRegion::Warszawa:		Temperature += 0.5f; break;
	case ELastNeonRegion::Gdansk:		Temperature += 0.5f; break; // wybrzeże
	case ELastNeonRegion::Katowice:		Temperature += 0.5f; break; // przemysł
	case ELastNeonRegion::Krakow:
	default: break;
	}

	// Stan regionu NEON-a: neon emituje ciepło, roślinność chłodzi.
	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GameInstance = World->GetGameInstance())
		{
			if (UNeonWorldSubsystem* Neon = GameInstance->GetSubsystem<UNeonWorldSubsystem>())
			{
				const FNeonRegionState State = Neon->GetRegionState(Region);
				Temperature += State.NeonLevel * 0.3f;
				Temperature -= State.Vegetation * 0.2f;

				// Doba: noc chłodniej o 4°C, płynnie wokół południa.
				const float Hour = Neon->GetWorldHour();
				Temperature -= 2.0f - 2.0f * FMath::Cos((Hour - 14.0f) / 24.0f * 2.0f * PI);
			}
		}
	}

	// Sama pogoda też zmienia temperaturę.
	switch (CurrentWeather)
	{
	case ELastNeonWeather::Snow:		Temperature -= 2.0f; break;
	case ELastNeonWeather::Rain:		Temperature -= 1.0f; break;
	case ELastNeonWeather::NeonStorm:	Temperature += 1.0f; break;
	case ELastNeonWeather::Clear:
	default: break;
	}

	return Temperature;
}

float UWeatherSubsystem::GetManaRegenMultiplier() const
{
	if (CurrentWeather == ELastNeonWeather::NeonStorm)
	{
		return 1.5f;
	}
	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GameInstance = World->GetGameInstance())
		{
			if (UNeonWorldSubsystem* Neon = GameInstance->GetSubsystem<UNeonWorldSubsystem>())
			{
				if (Neon->TodaysEvent.Title == TEXT("Anomalia magiczna"))
				{
					return 1.3f;
				}
			}
		}
	}
	return 1.0f;
}

float UWeatherSubsystem::GetCreatureActivityMultiplier() const
{
	switch (CurrentWeather)
	{
	case ELastNeonWeather::NeonStorm:	return 1.4f; // wyładowania pobudzają stworzenia
	case ELastNeonWeather::Rain:		return 0.85f;
	case ELastNeonWeather::Snow:		return 0.8f;
	case ELastNeonWeather::Clear:
	default:							return 1.0f;
	}
}

void UWeatherSubsystem::ApplyWeatherToPlayer(ALastNeonCharacter* Player)
{
	if (!Player)
	{
		return;
	}
	USurvivalComponent* Survival = Player->SurvivalComponent;
	if (!Survival || !Survival->IsAlive())
	{
		return;
	}

	// Mróz: organizm zużywa energię na ogrzewanie; bez energii traci zdrowie.
	const float Temperature = GetCurrentTemperature();
	if (Temperature < 0.0f)
	{
		const float EnergyCost = 0.4f + FMath::Abs(Temperature) * 0.08f; // porcja na 5 s
		if (!Survival->SpendEnergy(EnergyCost))
		{
			Survival->ApplyDamage(0.5f);
		}
	}

	// Burza neonowa / anomalia: dodatkowa mana ponad bazową regenerację.
	// SurvivalComponent nie ma AddMana — modyfikujemy publiczne pole z clampem.
	const float ManaMultiplier = GetManaRegenMultiplier();
	if (ManaMultiplier > 1.0f)
	{
		const float BonusMana = Survival->ManaRegenPerSecond * (ManaMultiplier - 1.0f) * 5.0f;
		Survival->Mana = FMath::Clamp(Survival->Mana + BonusMana, 0.0f, Survival->MaxMana);
	}
}

void UWeatherSubsystem::SpawnWeatherFX(ALastNeonCharacter* Player)
{
	if (!Player)
	{
		return;
	}

	UNiagaraSystem* FX = nullptr;
	switch (CurrentWeather)
	{
	case ELastNeonWeather::Rain:		FX = RainFX; break;
	case ELastNeonWeather::Snow:		FX = SnowFX; break;
	case ELastNeonWeather::NeonStorm:	FX = StormFX; break;
	case ELastNeonWeather::Clear:
	default: break;
	}
	if (!FX)
	{
		return; // brak assetu FX — pogoda działa czysto logicznie
	}

	// System spawnowany nad graczem co tick pogody; asset powinien być
	// krótkożyjący (sam się kończy) albo zapętlony z krótkim czasem życia.
	const FVector SpawnLocation = Player->GetActorLocation() + FVector(0.0f, 0.0f, 600.0f);
	UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), FX, SpawnLocation);
}

void UWeatherSubsystem::WeatherTick()
{
	// Nowy dzień gry = nowa pogoda (NEON w tym samym czasie losuje wydarzenie).
	const FDateTime Today = FDateTime::Now().GetDate();
	if (Today != LastWeatherDate)
	{
		LastWeatherDate = Today;
		if (UQBRAINSubsystem* QBRAIN = GetQBRAIN())
		{
			QBRAIN->RequestForecast();
		}
		RefreshDailyWeather();
	}
	// Wydarzenie NEON-a mogło pojawić się po naszym losowaniu — burza ma pierwszeństwo.
	else if (CurrentWeather != ELastNeonWeather::NeonStorm && IsNeonStormForcedByEvent())
	{
		SetWeather(ELastNeonWeather::NeonStorm);
	}

	if (ALastNeonCharacter* Player = Cast<ALastNeonCharacter>(UGameplayStatics::GetPlayerCharacter(GetWorld(), 0)))
	{
		ApplyWeatherToPlayer(Player);
		SpawnWeatherFX(Player);
	}
}
