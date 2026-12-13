#include "ContractComponent.h"

#include "Dom/JsonObject.h"
#include "FateComponent.h"
#include "HttpModule.h"
#include "InventoryComponent.h"
#include "KarmaComponent.h"
#include "NPC/NPCCharacter.h"
#include "NPC/ReputationSubsystem.h"
#include "PlayerAccountSubsystem.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "SurvivalComponent.h"
#include "World/WorldMapTypes.h"

UContractComponent::UContractComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

FString UContractComponent::GetPlayerName() const
{
	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GameInstance = World->GetGameInstance())
		{
			if (UPlayerAccountSubsystem* Accounts = GameInstance->GetSubsystem<UPlayerAccountSubsystem>())
			{
				if (Accounts->IsLoggedIn())
				{
					return Accounts->GetCurrentAccount().Username;
				}
			}
		}
	}
	return GetOwner() ? GetOwner()->GetName() : TEXT("Marcus");
}

TArray<FContract> UContractComponent::GetAcceptedContracts() const
{
	TArray<FContract> Result;
	for (const FContract& Contract : BoardContracts)
	{
		if (Contract.Status == EContractStatus::Accepted)
		{
			Result.Add(Contract);
		}
	}
	for (const FContract& Contract : GuildContracts)
	{
		if (Contract.Status == EContractStatus::Accepted)
		{
			Result.Add(Contract);
		}
	}
	return Result;
}

bool UContractComponent::GetContract(FName ContractId, FContract& OutContract) const
{
	for (const FContract& Contract : BoardContracts)
	{
		if (Contract.ContractId == ContractId)
		{
			OutContract = Contract;
			return true;
		}
	}
	for (const FContract& Contract : GuildContracts)
	{
		if (Contract.ContractId == ContractId)
		{
			OutContract = Contract;
			return true;
		}
	}
	return false;
}

FContract* UContractComponent::FindContractMutable(FName ContractId)
{
	for (FContract& Contract : BoardContracts)
	{
		if (Contract.ContractId == ContractId)
		{
			return &Contract;
		}
	}
	for (FContract& Contract : GuildContracts)
	{
		if (Contract.ContractId == ContractId)
		{
			return &Contract;
		}
	}
	return nullptr;
}

void UContractComponent::SendContractRequest(const FString& Path, const FString& Verb, const FString& Body,
	void (UContractComponent::*Callback)(FHttpRequestPtr, FHttpResponsePtr, bool))
{
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(NeonCoreEndpoint + Path);
	Request->SetVerb(Verb);
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	if (!Body.IsEmpty())
	{
		Request->SetContentAsString(Body);
	}
	Request->OnProcessRequestComplete().BindUObject(this, Callback);
	Request->ProcessRequest();
}

void UContractComponent::RefreshContracts()
{
	const FString Path = FString::Printf(TEXT("/contracts?player=%s"), *GetPlayerName());
	SendContractRequest(Path, TEXT("GET"), FString(), &UContractComponent::OnContractsResponse);
}

void UContractComponent::AcceptContract(FName ContractId)
{
	const FString Body = FString::Printf(TEXT("{\"player\":\"%s\",\"contract_id\":\"%s\"}"),
		*GetPlayerName(), *ContractId.ToString());
	SendContractRequest(TEXT("/contracts/accept"), TEXT("POST"), Body, &UContractComponent::OnAcceptResponse);
}

void UContractComponent::CompleteContract(FName ContractId)
{
	const FString Body = FString::Printf(TEXT("{\"player\":\"%s\",\"contract_id\":\"%s\"}"),
		*GetPlayerName(), *ContractId.ToString());
	SendContractRequest(TEXT("/contracts/complete"), TEXT("POST"), Body, &UContractComponent::OnCompleteResponse);
}

static TSharedPtr<FJsonObject> ParseJsonBody(FHttpResponsePtr Response, bool bWasSuccessful)
{
	if (!bWasSuccessful || !Response.IsValid() || Response->GetResponseCode() >= 400)
	{
		return nullptr;
	}
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return nullptr;
	}
	return Root;
}

FContract UContractComponent::ParseContractJson(const TSharedPtr<FJsonObject>& Object, EContractKind Kind) const
{
	FContract Contract;
	Contract.Kind = Kind;
	Contract.ContractId = FName(*Object->GetStringField(TEXT("id")));
	Contract.Title = Object->GetStringField(TEXT("title"));
	Contract.TargetId = Object->GetStringField(TEXT("target_id"));
	Contract.TargetName = Object->GetStringField(TEXT("target_name"));
	Contract.TargetKind = Object->GetStringField(TEXT("target_kind"));
	Contract.RewardCoins = static_cast<float>(Object->GetNumberField(TEXT("reward")));
	Contract.AliveRewardCoins = static_cast<float>(Object->GetNumberField(TEXT("alive_reward")));
	Contract.SilentRewardCoins = static_cast<float>(Object->GetNumberField(TEXT("silent_reward")));
	Contract.MinHunterReputation = static_cast<int32>(Object->GetNumberField(TEXT("min_hunter_reputation")));
	Contract.MinGuildReputation = static_cast<int32>(Object->GetNumberField(TEXT("min_guild_reputation")));
	Contract.ExpiresGeneration = static_cast<int32>(Object->GetNumberField(TEXT("expires_generation")));
	const FString RegionTag = Object->GetStringField(TEXT("region"));
	for (const ELastNeonRegion Region : { ELastNeonRegion::BielskoBiala, ELastNeonRegion::Krakow, ELastNeonRegion::Wroclaw,
		ELastNeonRegion::Warszawa, ELastNeonRegion::Gdansk, ELastNeonRegion::Poznan, ELastNeonRegion::Lodz,
		ELastNeonRegion::Szczecin, ELastNeonRegion::Lublin, ELastNeonRegion::Katowice, ELastNeonRegion::Bialystok,
		ELastNeonRegion::Rzeszow, ELastNeonRegion::Torun, ELastNeonRegion::Bydgoszcz, ELastNeonRegion::Opole,
		ELastNeonRegion::Kielce, ELastNeonRegion::Olsztyn, ELastNeonRegion::GorzowWielkopolski, ELastNeonRegion::ZielonaGora })
	{
		if (GetLastNeonRegionTagName(Region).ToString() == RegionTag)
		{
			Contract.Region = Region;
			break;
		}
	}
	const FString Status = Object->GetStringField(TEXT("status"));
	Contract.Status = Status == TEXT("accepted") ? EContractStatus::Accepted
		: Status == TEXT("completed") ? EContractStatus::Completed
		: Status == TEXT("failed") ? EContractStatus::Failed
		: Status == TEXT("expired") ? EContractStatus::Expired
		: EContractStatus::Available; // rdzeń: "open" = dostępny
	return Contract;
}

void UContractComponent::ParseContractsJson(const TSharedPtr<FJsonObject>& Root)
{
	BoardContracts.Reset();
	GuildContracts.Reset();
	const TArray<TSharedPtr<FJsonValue>>* Board = nullptr;
	if (Root->TryGetArrayField(TEXT("bounty_board"), Board))
	{
		for (const TSharedPtr<FJsonValue>& Value : *Board)
		{
			BoardContracts.Add(ParseContractJson(Value->AsObject(), EContractKind::BountyHunter));
		}
	}
	const TArray<TSharedPtr<FJsonValue>>* Guild = nullptr;
	if (Root->TryGetArrayField(TEXT("guild_offers"), Guild))
	{
		for (const TSharedPtr<FJsonValue>& Value : *Guild)
		{
			GuildContracts.Add(ParseContractJson(Value->AsObject(), EContractKind::GuildAssassin));
		}
	}
	const TSharedPtr<FJsonObject>* CareerObject = nullptr;
	if (Root->TryGetObjectField(TEXT("career"), CareerObject))
	{
		Career.HunterReputation = static_cast<int32>((*CareerObject)->GetNumberField(TEXT("hunter_reputation")));
		Career.HunterRank = (*CareerObject)->GetStringField(TEXT("hunter_rank"));
		Career.HunterContractsCompleted = static_cast<int32>((*CareerObject)->GetNumberField(TEXT("hunter_completed")));
		Career.GuildReputation = static_cast<int32>((*CareerObject)->GetNumberField(TEXT("guild_reputation")));
		Career.GuildRank = (*CareerObject)->GetStringField(TEXT("guild_rank"));
		Career.GuildContractsCompleted = static_cast<int32>((*CareerObject)->GetNumberField(TEXT("guild_completed")));
		Career.CoinsEarned = static_cast<float>((*CareerObject)->GetNumberField(TEXT("coins_earned")));
		Career.bHideoutAccess = (*CareerObject)->GetBoolField(TEXT("hideout_access"));
		Career.bFalseIdentity = (*CareerObject)->GetBoolField(TEXT("false_identity"));
	}
	OnContractsUpdated.Broadcast();
}

void UContractComponent::OnContractsResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	if (TSharedPtr<FJsonObject> Root = ParseJsonBody(Response, bWasSuccessful))
	{
		ParseContractsJson(Root);
		return;
	}
	// Rdzeń niedostępny: tablica offline (źródłem prawdy pozostaje rdzeń).
	BuildOfflineBoard();
	OnContractsUpdated.Broadcast();
}

void UContractComponent::OnAcceptResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	if (TSharedPtr<FJsonObject> Root = ParseJsonBody(Response, bWasSuccessful))
	{
		const TSharedPtr<FJsonObject>* ContractObject = nullptr;
		if (Root->TryGetObjectField(TEXT("contract"), ContractObject))
		{
			const FName ContractId = FName(*(*ContractObject)->GetStringField(TEXT("id")));
			if (FContract* Contract = FindContractMutable(ContractId))
			{
				Contract->Status = EContractStatus::Accepted;
			}
		}
		OnContractsUpdated.Broadcast();
	}
}

void UContractComponent::OnCompleteResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	if (TSharedPtr<FJsonObject> Root = ParseJsonBody(Response, bWasSuccessful))
	{
		// Odpowiedź rdzenia: {ok, contract: {id...}, reward_paid, career, evidence, neon_message}.
		const TSharedPtr<FJsonObject>* ContractObject = nullptr;
		if (Root->TryGetObjectField(TEXT("contract"), ContractObject) && ContractObject && (*ContractObject).IsValid())
		{
			const FName ContractId = FName(*(*ContractObject)->GetStringField(TEXT("id")));
			double RewardPaid = 0.0;
			Root->TryGetNumberField(TEXT("reward_paid"), RewardPaid);
			const float Reward = static_cast<float>(RewardPaid);
			if (FContract* Contract = FindContractMutable(ContractId))
			{
				Contract->Status = EContractStatus::Completed;
			}
			// Wypłata trafia do monet inwentarza (rdzeń prowadzi księgę kariery).
			if (GetOwner() && Reward > 0.0f)
			{
				if (UInventoryComponent* Inventory = GetOwner()->FindComponentByClass<UInventoryComponent>())
				{
					Inventory->AddResource(ELastNeonResource::Coins, FMath::RoundToInt(Reward));
				}
			}
			OnContractCompleted.Broadcast(ContractId, Reward);
			OnContractsUpdated.Broadcast();
			RefreshContracts();
		}
	}
}

void UContractComponent::BuildOfflineBoard()
{
	BoardContracts.Reset();
	GuildContracts.Reset();
	// Offline: łowca poluje na winnych NPC ze świata (reakcja HuntBounty
	// albo aktywna nagroda regionu). Bez rdzenia gildia milczy.
	UWorld* World = GetWorld();
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	UReputationSubsystem* Reputation = GameInstance ? GameInstance->GetSubsystem<UReputationSubsystem>() : nullptr;
	if (!Reputation)
	{
		return;
	}
	int32 Index = 0;
	for (ANPCCharacter* NPC : Reputation->GetAllNPCs())
	{
		if (!NPC || NPC->IsDead())
		{
			continue;
		}
		const bool bGuilty = Reputation->IsBountyActive(NPC->NPCId.ToString(), NPC->HomeRegion)
			|| NPC->GetReactionForPlayer(GetOwner()) == ENPCReaction::HuntBounty;
		if (!bGuilty)
		{
			continue;
		}
		FContract Contract;
		Contract.ContractId = FName(*FString::Printf(TEXT("OFFLINE_HUNT_%d"), Index++));
		Contract.Kind = EContractKind::BountyHunter;
		Contract.Title = FString::Printf(TEXT("Kontrakt na %s (offline)"), *NPC->DisplayName);
		Contract.TargetId = NPC->NPCId.ToString();
		Contract.TargetName = NPC->DisplayName;
		Contract.TargetKind = TEXT("npc");
		Contract.Region = NPC->HomeRegion;
		Contract.RewardCoins = 120.0f;
		Contract.AliveRewardCoins = 180.0f;
		BoardContracts.Add(Contract);
	}
}

bool UContractComponent::IsContractTarget(AActor* Target) const
{
	if (!Target)
	{
		return false;
	}
	FString TargetId;
	if (const ANPCCharacter* NPC = Cast<ANPCCharacter>(Target))
	{
		TargetId = NPC->NPCId.ToString();
	}
	else
	{
		TargetId = FString::Printf(TEXT("player:%s"), *UReputationSubsystem::ResolvePlayerName(Target));
	}
	for (const FContract& Contract : GetAcceptedContracts())
	{
		if (Contract.TargetId == TargetId)
		{
			return true;
		}
	}
	return false;
}

bool UContractComponent::CaptureGuiltyAlive(AActor* Target)
{
	if (!Target || !GetOwner() || !IsContractTarget(Target))
	{
		return false;
	}
	USurvivalComponent* TargetSurvival = Target->FindComponentByClass<USurvivalComponent>();
	if (!TargetSurvival || !TargetSurvival->IsAlive() || TargetSurvival->GetHealthPercent() > 0.25f)
	{
		return false; // cel musi być obezwładniony (HP <= 25%)
	}
	// Pojmanie żywcem: NEON rozlicza czyn (karma +12, moralność +10),
	// rdzeń wypłaca alive_reward przy CompleteContract.
	if (UFateComponent* Fate = GetOwner()->FindComponentByClass<UFateComponent>())
	{
		Fate->RegisterKillDeed(ELastNeonDeed::CapturedGuiltyAlive,
			Cast<ANPCCharacter>(Target) ? Cast<ANPCCharacter>(Target)->NPCId.ToString()
				: FString::Printf(TEXT("player:%s"), *UReputationSubsystem::ResolvePlayerName(Target)),
			Cast<ANPCCharacter>(Target) ? TEXT("npc") : TEXT("player"),
			false, false, true, TEXT("capture"));
	}
	// Pojmany cel znika ze świata (odstawiony straży) — bez zabójstwa.
	Target->Destroy();
	return true;
}
