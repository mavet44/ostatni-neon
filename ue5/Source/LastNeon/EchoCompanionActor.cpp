#include "EchoCompanionActor.h"
#include "Components/StaticMeshComponent.h"
#include "SurvivalComponent.h"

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

void AEchoCompanionActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	AActor* Target = FollowTarget.Get();
	if (!Target)
	{
		return;
	}

	const FVector TargetLocation = Target->GetActorLocation()
		- Target->GetActorForwardVector() * FollowDistance
		+ Target->GetActorRightVector() * 80.0f
		+ FVector(0.0f, 0.0f, 40.0f);

	const FVector NewLocation = FMath::VInterpTo(GetActorLocation(), TargetLocation, DeltaTime, 3.0f);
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
