#include "UI/ContractWidget.h"

#include "Components/TextBlock.h"
#include "ContractComponent.h"
#include "World/WorldMapTypes.h"

void UContractWidget::BindToPlayer(AActor* Player)
{
	Contracts = Player ? Player->FindComponentByClass<UContractComponent>() : nullptr;
	if (Contracts.IsValid())
	{
		Contracts->OnContractsUpdated.AddDynamic(this, &UContractWidget::HandleContractsUpdated);
		Contracts->RefreshContracts();
	}
	RebuildText();
}

void UContractWidget::SetGuildTab(bool bNewGuildTab)
{
	bGuildTab = bNewGuildTab;
	RebuildText();
}

void UContractWidget::AcceptContract(FName ContractId)
{
	if (Contracts.IsValid())
	{
		Contracts->AcceptContract(ContractId);
	}
}

void UContractWidget::CompleteContract(FName ContractId)
{
	if (Contracts.IsValid())
	{
		Contracts->CompleteContract(ContractId);
	}
}

void UContractWidget::RefreshContracts()
{
	if (Contracts.IsValid())
	{
		Contracts->RefreshContracts();
	}
}

void UContractWidget::HandleContractsUpdated()
{
	RebuildText();
}

FString UContractWidget::BuildContractLine(const FContract& Contract) const
{
	FString Line = FString::Printf(TEXT("[%s] %s — cel: %s (%s, %s)\n  Nagroda: %.0f monet"),
		*Contract.ContractId.ToString(), *Contract.Title, *Contract.TargetName,
		*GetLastNeonRegionDisplayName(Contract.Region),
		*GetIslandDisplayName(GetIslandForRegion(Contract.Region)), Contract.RewardCoins);
	if (Contract.Kind == EContractKind::BountyHunter && Contract.AliveRewardCoins > Contract.RewardCoins)
	{
		Line += FString::Printf(TEXT(" | żywcem: %.0f monet i lepsza karma"), Contract.AliveRewardCoins);
	}
	if (Contract.Kind == EContractKind::GuildAssassin && Contract.SilentRewardCoins > Contract.RewardCoins)
	{
		Line += FString::Printf(TEXT(" | cicho bez świadków: %.0f monet (karma i tak wraca)"), Contract.SilentRewardCoins);
	}
	Line += FString::Printf(TEXT(" | %s"), *GetContractStatusDisplayName(Contract.Status));
	return Line;
}

void UContractWidget::RebuildText()
{
	if (!Contracts.IsValid())
	{
		if (ContractText)
		{
			ContractText->SetText(FText::FromString(TEXT("Brak komponentu kontraktów.")));
		}
		return;
	}
	// Atomowy ornament NEON-a: orbitale oddzielają sekcje (UI monochromatyczne).
	const FString AtomSeparator = TEXT("\n  . - * - . - * - . - * - .\n");
	FString Text = bGuildTab
		? TEXT("GILDIA ZABÓJCÓW — tajne zlecenia\nNEON zna prawdę o każdym cichym zabójstwie; karma wraca w czasie.")
		: TEXT("TABLICA ŁOWCÓW NAGRÓD — kontrakty na winnych\nPojmanie żywcem daje większą nagrodę i lepszą karmę.");
	Text += AtomSeparator;
	const TArray<FContract> List = bGuildTab ? Contracts->GetGuildContracts() : Contracts->GetBoardContracts();
	if (List.IsEmpty())
	{
		Text += bGuildTab
			? TEXT("Gildia milczy. Wróć do kryjówki po zmroku.")
			: TEXT("Tablica jest pusta. Archipelag oddycha spokojnie... na razie.");
	}
	for (const FContract& Contract : List)
	{
		Text += BuildContractLine(Contract) + TEXT("\n");
	}
	if (ContractText)
	{
		ContractText->SetText(FText::FromString(Text));
	}
	if (CareerText)
	{
		const FCareerState Career = Contracts->GetCareer();
		CareerText->SetText(FText::FromString(FString::Printf(
			TEXT("Łowca: %s (%d rep., %d kontraktów)  |  Gildia: %s (%d rep., %d zleceń)  |  Zarobiono: %.0f monet%s"),
			*Career.HunterRank, Career.HunterReputation, Career.HunterContractsCompleted,
			*Career.GuildRank, Career.GuildReputation, Career.GuildContractsCompleted,
			Career.CoinsEarned,
			Career.bFalseIdentity ? TEXT("  |  Gildia chroni cię fałszywą tożsamością") : TEXT(""))));
	}
}
