#include "LastNeonPlayerState.h"
#include "LastNeonCharacter.h"
#include "FateComponent.h"
#include "ProgressionComponent.h"
#include "Net/UnrealNetwork.h"

ALastNeonPlayerState::ALastNeonPlayerState()
{
	// APlayerState replikuje się domyślnie; jawnie dla czytelności.
	SetReplicates(true);
}

void ALastNeonPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ALastNeonPlayerState, AccountName);
	DOREPLIFETIME(ALastNeonPlayerState, bIsAdminAccount);
	DOREPLIFETIME(ALastNeonPlayerState, FatePath);
	DOREPLIFETIME(ALastNeonPlayerState, MoralityScore);
	DOREPLIFETIME(ALastNeonPlayerState, PlayerLevel);
	DOREPLIFETIME(ALastNeonPlayerState, CurrentRegion);
}

void ALastNeonPlayerState::SetAccountInfo(const FString& InAccountName, bool bInIsAdmin, ELastNeonRegion InRegion)
{
	// Dane konta ustala wyłącznie serwer (klient nie może podszyć się pod admina).
	if (!HasAuthority())
	{
		return;
	}

	AccountName = InAccountName;
	bIsAdminAccount = bInIsAdmin;
	CurrentRegion = InRegion;

	// Wyświetlana nazwa gracza (PlayerName też replikuje się z APlayerState).
	if (!AccountName.IsEmpty())
	{
		SetPlayerName(AccountName);
	}
}

void ALastNeonPlayerState::UpdateFromComponents(ALastNeonCharacter* Character)
{
	if (!HasAuthority() || !Character)
	{
		return;
	}

	if (Character->FateComponent)
	{
		MoralityScore = Character->FateComponent->MoralityScore;
		const EFatePath NewPath = Character->FateComponent->GetFatePath();
		if (NewPath != FatePath)
		{
			FatePath = NewPath;
			// Serwer/listen-host: ten sam sygnał co OnRep u klientów.
			OnFatePathChanged.Broadcast(FatePath, MoralityScore);
		}
	}

	if (Character->ProgressionComponent)
	{
		PlayerLevel = Character->ProgressionComponent->Level;
	}
}

void ALastNeonPlayerState::SetCurrentRegion(ELastNeonRegion InRegion)
{
	if (!HasAuthority())
	{
		return;
	}

	CurrentRegion = InRegion;
}

void ALastNeonPlayerState::OnRep_AccountName()
{
	if (!AccountName.IsEmpty())
	{
		SetPlayerName(AccountName);
	}
}

void ALastNeonPlayerState::OnRep_FatePath()
{
	OnFatePathChanged.Broadcast(FatePath, MoralityScore);
}
