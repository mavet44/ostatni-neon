#include "EchoCompanionActor.h"
#include "Components/StaticMeshComponent.h"
#include "SurvivalComponent.h"
#include "NeonWorldSubsystem.h"

AEchoCompanionActor::AEchoCompanionActor()
{
	PrimaryActorTick.bCanEverTick = true;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	RootComponent = MeshComponent;
	MeshComponent->SetCollisionProfileName(TEXT("NoCollision"));
}

void AEchoCompanionActor::SetFollowTarget(AActor* Target)
{
	FollowTarget = Target;
}

void AEchoCompanionActor::WarnAboutEarthquake(ELastNeonRegion Region, float Magnitude)
{
	bSeismicAlert = true;
	AlertMagnitude = Magnitude;
	// Alert trwa przez wstrząs główny i chwilę po nim (faza ostrzeżenia + drżenie).
	SeismicAlertEndTime = GetWorld()->GetTimeSeconds() + 20.0f + Magnitude * 2.0f;

	// Komunikat do Marcusa głosem NEON-a (ten sam kanał co wydarzenia świata).
	if (UGameInstance* GameInstance = GetWorld()->GetGameInstance())
	{
		if (UNeonWorldSubsystem* Neon = GameInstance->GetSubsystem<UNeonWorldSubsystem>())
		{
			Neon->OnNeonMessage.Broadcast(TEXT("Echo — ostrzeżenie sejsmiczne"),
				FString::Printf(TEXT("Wykrywam narastające drgania w regionie %s (magnituda %.1f). Trzymam się blisko ciebie, Marcusie — stań na otwartej przestrzeni, z dala od budowli i ruin."),
					*GetLastNeonRegionDisplayName(Region), Magnitude));
		}
	}
}

void AEchoCompanionActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	AActor* Target = FollowTarget.Get();
	if (!Target)
	{
		return;
	}

	// Alert sejsmiczny kończy się po wstrząsie — Echo wraca do zwykłego podążania.
	if (bSeismicAlert && GetWorld()->GetTimeSeconds() >= SeismicAlertEndTime)
	{
		bSeismicAlert = false;
	}

	FVector TargetLocation;
	float InterpSpeed = 3.0f;
	if (bSeismicAlert)
	{
		// Bezpieczne miejsce przy Marcusie: tuż obok niego, wyżej i szybciej,
		// z dala od budowli, które mogłyby się zawalić.
		TargetLocation = Target->GetActorLocation()
			+ Target->GetActorRightVector() * 100.0f
			+ FVector(0.0f, 0.0f, 90.0f);
		InterpSpeed = 5.0f;
	}
	else
	{
		TargetLocation = Target->GetActorLocation()
			- Target->GetActorForwardVector() * FollowDistance
			+ Target->GetActorRightVector() * 80.0f
			+ FVector(0.0f, 0.0f, 40.0f);
	}

	const FVector NewLocation = FMath::VInterpTo(GetActorLocation(), TargetLocation, DeltaTime, InterpSpeed);
	SetActorLocation(NewLocation);

	SupportTick(DeltaTime);
}

void AEchoCompanionActor::SupportTick(float DeltaTime)
{
	SupportTimer += DeltaTime;
	if (SupportTimer < 5.0f)
	{
		return;
	}
	SupportTimer = 0.0f;

	AActor* Target = FollowTarget.Get();
	if (!Target)
	{
		return;
	}

	if (USurvivalComponent* Survival = Target->FindComponentByClass<USurvivalComponent>())
	{
		// Technomanta: aura regeneracji many + leczenie przy niskim zdrowiu.
		Survival->BonusManaRegen = 1.2f;
		if (Survival->GetHealthPercent() < 0.5f)
		{
			Survival->Heal(HealAmount);
		}
	}
}
